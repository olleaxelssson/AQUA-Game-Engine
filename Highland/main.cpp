#include "common.h"
#include "bgfx_utils.h"
#include "entry/input.h"
#include "entry/cmd.h"
#include "imgui/imgui.h"
#include "scene.h"
using namespace highland;

class Highland : public entry::AppI {
    Renderer renderer;
    Scene scene;
    Recording recording;
    Stream stream;
    Clock clock;
    FrameTime timer;
    entry::MouseState mouse{};
    uint32_t width,height,debug=0,flags=BGFX_RESET_NONE;
    int selected=0;
    bool paused=false,driveTest=false;
    const char* status="Ready";
    const char* path="../../../Highland.scene";
public:
    Highland(const char* n,const char* d,const char* url):AppI(n,d,url){}
    void init(int32_t argc,const char* const* argv,uint32_t w,uint32_t h) override {
        Args args(argc,argv);
        width=w;height=h;
        bgfx::Init init;
        init.type=args.m_type;init.vendorId=args.m_pciId;
        init.swapChain.nwh=entry::getNativeWindowHandle(entry::kDefaultWindowHandle);
        init.swapChain.width=w;init.swapChain.height=h;
        init.reset=flags;
        if(!bgfx::init(init)) std::abort();
        renderer.init();
        imguiCreate();
        for(int i=1;i<argc;i++)if(std::string(argv[i])=="--drive-test")driveTest=true;
        if(!driveTest && std::filesystem::exists(path)) status=load(scene,path)?"Restored":"Invalid save";
        recording.begin(scene.car);
        timer.reset();
    }
    void panel(){
        namespace ui=ImGui;
        ui::SetNextWindowPos({18,18},ImGuiCond_FirstUseEver);
        ui::SetNextWindowSize({264,0});
        ui::PushStyleVar(ImGuiStyleVar_WindowPadding,{16,14});
        ui::PushStyleVar(ImGuiStyleVar_WindowRounding,10);
        ui::PushStyleColor(ImGuiCol_WindowBg,ImVec4(.045f,.075f,.105f,.94f));
        ui::Begin("Highland",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoSavedSettings);
        ui::TextColored({1,.69f,.38f,1},"H I G H L A N D    /    02");
        ui::Text("%.0f km/h    %+.0f m",scene.car.motor.speed*3.6f,scene.car.pos.z);
        ui::TextDisabled("%s   %.0f FPS",bgfx::getRendererName(bgfx::getRendererType()),ui::GetIO().Framerate);
        ui::Separator();
        ui::Text("W/S  Drive     A/D  Steer");
        ui::Text("Space  Brake   F7   VSync");
        if(ui::Button(paused?"Resume":"Pause"))paused=!paused;
        ui::SameLine();
        if(ui::Button("Reset")){bool assist=scene.car.assist;scene.car={};scene.car.assist=assist;recording.begin(scene.car);paused=false;}
        ui::SameLine();
        if(ui::Button("Replay")){recording.replay(scene.car);paused=false;}
        if(recording.playing)ui::TextColored({1,.72f,.4f,1},"Replay  %.1f s",recording.cursor*tick);
        if(ui::Checkbox("Driving assist",&scene.car.assist)){
            scene.car.targetX=scene.car.pos.x;
            recording.begin(scene.car);
        }
        if(ui::CollapsingHeader("Driving data")){
            auto& m=scene.car.motor;
            ui::Text("Steer %+.1f deg   %+.2f g",m.steer*57.29578f,m.sideG);
            ui::Text("Acceleration %+.1f m/s^2",m.accel);
            ui::Text("Impacts %d    %s",scene.car.impacts,m.braking?"Braking":scene.car.limiting?"Following":"");
            ui::Text("Surface   %s",std::abs(scene.car.pos.x)>shoulder?"Gravel":"Asphalt");
        }
        if(ui::CollapsingHeader("Scene editor",ImGuiTreeNodeFlags_DefaultOpen)){
            ui::PushItemWidth(125);
            ui::Combo("Material",&selected,"Car paint\0Pines\0Asphalt\0");
            ui::ColorEdit3("Tint",scene.materials()[selected]->rgb,ImGuiColorEditFlags_NoInputs);
            ui::SliderFloat("Daylight",&scene.light,0,1,"%.2f");
            ui::SliderFloat("Forest",&scene.density,0,1,"%.2f");
            ui::Checkbox("Contact shadows",&scene.shadows);
            ui::PopItemWidth();
            if(ui::Button("Save"))status=save(scene,path)?"Saved":"Save failed";
            ui::SameLine();
            if(ui::Button("Load")){
                if(load(scene,path)){recording.begin(scene.car);status="Loaded";}
                else status="Load failed";
            }
            ui::SameLine();ui::TextDisabled("%s",status);
        }
        if(ui::CollapsingHeader("Rendering")){
            ui::Text("Cell %d   /   %d active",stream.center,int(stream.cells.size()));
            ui::Text("%d instances   %d draws",renderer.stats.objects,renderer.stats.draws);
            ui::Text("%u culled   %u dropped",renderer.stats.culled,renderer.stats.dropped);
            ui::Text("Save and switch");
            const char* labels[]={"D3D11","Vulkan","OpenGL"};
            const char* args[]={"--d3d11","--vk","--gl"};
            for(int i=0;i<3;i++){
                if(i)ui::SameLine();
                if(ui::Button(labels[i])){
                    if(save(scene,path)){entry::setRestartArgs(args[i]);cmdExec("app restart");}
                    else status="Save failed";
                }
            }
        }
        ui::End();ui::PopStyleColor();ui::PopStyleVar(2);
    }
    bool update() override {
        if(entry::processEvents(width,height,debug,flags,&mouse))return false;
        timer.frame();
        if(!width||!height){bgfx::frame();return true;}
        imguiBeginFrame(mouse.m_mx,mouse.m_my,mouse.m_buttons[entry::MouseButton::Left]?IMGUI_MBUT_LEFT:0,mouse.m_mz,uint16_t(width),uint16_t(height));
        panel();
        auto down=[](entry::Key::Enum k){return int(inputGetKeyState(k));};
        using K=entry::Key;
        Input u{down(K::KeyW)-down(K::KeyS),down(K::KeyD)-down(K::KeyA),bool(down(K::Space))};
        if(ImGui::GetIO().WantCaptureKeyboard)u={};
        if(driveTest)u={1,0,false};
        if(!paused)clock.advance(bx::toSeconds<double>(timer.getDeltaTime()),[&]{
            if(paused)return;
            bool replay=recording.playing;
            recording.run(scene.car,u);
            if(replay&&!recording.playing)paused=true;
        });
        stream.update(scene.car.pos.z);
        compose(renderer,scene,stream);
        renderer.submit(uint16_t(width),uint16_t(height),scene.car.pos.x,scene.car.pos.z);
        imguiEndFrame();
        bgfx::frame();
        return true;
    }
    int shutdown() override {
        imguiDestroy();renderer.destroy();bgfx::shutdown();return 0;
    }
};
ENTRY_IMPLEMENT_MAIN(Highland,"Highland","Road streaming sandbox","");
