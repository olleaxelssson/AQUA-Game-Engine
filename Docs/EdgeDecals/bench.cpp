// EdgeBench d3d11 Runtime/shaders build/edges/images
#include "window.hpp"
#include <engine/edgedecals.hpp>
#include <engine/flat.hpp>
#include <engine/bevel.hpp>
#include <engine/vertexpaint.hpp>
#include <engine/channelpack.hpp>

using Clock = std::chrono::steady_clock;
static double ms(Clock::time_point from) {
    return std::chrono::duration<double,std::milli>(Clock::now()-from).count();
}

static Level sample() {
    Level l;
    l.lights.clear();
    l.sun = {-.45f,1,-.6f};
    l.sunlight = 3.2f;
    l.ambient = .7f;
    l.look.bloom = 0;
    auto& box = l.objects.emplace_back();
    box.name = "Cabinet";
    box.transform = {{0,.88f,0},{0,.15f,0},{2.5f,1.68f,1.65f}};
    box.material.color = 0x185155;
    box.material.metallic = .35f;
    box.material.roughness = .54f;
    box.material.uneven = .45f;
    auto& floor = l.objects.emplace_back();
    floor.name = "Floor";
    floor.transform = {{0,-.12f,0},{},{32,.24f,32}};
    floor.material.color = 0x776a5d;
    floor.material.roughness = .9f;
    return l;
}

int main(int argc, char** argv) {
    bool bevel=argc==5 && std::string(argv[4])=="bevel";
    if(argc != 4 && !bevel) return 1;
    const fs::path out=argv[3];
    fs::create_directories(out);
    // Channel packing with mixed sizes, swizzles, inverted alpha and a constant.
    const auto rgb=(out/"rgb.png").string(), mask=(out/"mask.png").string();
    savePng({3,1,{10,20,30,40, 50,60,70,80, 90,100,110,120}},rgb);
    savePng({2,1,{0,0,0,255, 200,0,0,255}},mask);
    std::array<MaskChannel,4> slots{{{rgb,2},{mask},{rgb,3,0,true},{"",0,231}}};
    savePng(packChannels(slots),out/"packed.png");
    auto packed=readImage((out/"packed.png").string());
    const Picture expected{30,0,215,231, 70,100,175,231, 110,200,135,231};
    CHECK(packed.width==3 && packed.height==1 && packed.pixels==expected);
    auto l=sample();
    if(bevel){
        l.objects[0].material.roughness=.28f;
        l.objects[0].material.metallic=.55f;
        l.objects[0].material.uneven=.08f;
        l.sun={-.73f,.60f,-.32f};
    }
    auto mesh=readModel("@box");
    auto pose=l.matrices()[0];
    CHECK(edgeDecals(mesh,pose,0,{.angle=95}).empty());
    CHECK(edgeDecals(mesh,pose,0,{.shortest=2}).size()==4);
    CHECK(edgeDecals(std::span(mesh).first(3),pose,0,{}).empty());
    auto decals=edgeDecals(mesh,pose,0,{.width=bevel?.145f:.082f,.opacity=bevel?.58f:.92f,.breakup=.73f});
    CHECK(decals.size()==12);
    l.save(out/"Before.level");
    l.objects.insert(l.objects.end(),decals.begin(),decals.end());
    auto sharp=l;
    if(bevel){
        sharp.save(out/"Before.level");
        auto rounded=bevelMesh(mesh,pose,.08f,6);
        CHECK(rounded.size()==3*(12+12*12+8*36));
        using Point=std::array<float,3>;
        std::map<std::pair<Point,Point>,int> uses;
        auto point=[](Vec3 v)->Point{return {v.x,v.y,v.z};};
        for(size_t i=0;i<rounded.size();i+=3) for(int j=0;j<3;j++){
            auto& v=rounded[i+j];
            CHECK(std::abs(length(v.normal)-1)<1e-4f);
            ++uses[std::minmax(point(v.pos),point(rounded[i+(j+1)%3].pos))];
        }
        for(auto& e:uses) CHECK(e.second==2);
        // Support plane at the midpoint of the +X,+Y quarter circle.
        auto support=[](auto& vertices){
            float farthest=0;
            for(auto& v:vertices)
                farthest=std::max(farthest,(v.pos.x*2.5f+v.pos.y*1.68f)/std::sqrt(2.f));
            return farthest;
        };
        float retreat=support(mesh)-support(rounded);
        print("edge retreat metres",retreat);
        CHECK(std::abs(retreat-.08f*(std::sqrt(2.f)-1))<.00001f);
        bool rejected=false;
        try{bevelMesh(mesh,pose,1.f,4);}catch(const std::runtime_error&){rejected=true;}
        CHECK(rejected);
        auto file=fs::absolute(out)/("Rounded-"+std::to_string(Clock::now().time_since_epoch().count())+".vpaint");
        savePaint(file,rounded);
        l.objects[0].model=file.string();
        CHECK(readModel(file.string()).size()==rounded.size());
    }
    l.save(out/"After.level");
    auto loaded=Level::load(out/"After.level");
    CHECK(loaded.objects.size()==14 && loaded.objects.back().parent==0);
    CHECK(valueOf(*findComponent(loaded.objects.back(),"Decal"),"edge",0)==1);
    return withGraphics(argv[1],[&]{
        constexpr int w=1280,h=720;
        Jobs jobs{};
        Target dst{w,h};
        Lighting light(argv[2]);
        Camera camera{.eye={2.9f,2.4f,-3.6f},.target={0,.9f,0},.fov=41};
        if(bevel) camera.fov=36;
        Picture before;
        unsigned baseDraws=0;
        for(int pass=0;pass<4;pass++){
            bool on=pass==1 || pass==2;
            auto stage=on?loaded:bevel?sharp:sample();
            light.prepare(stage,jobs);
            auto poses=stage.matrices();
            Stats stats;
            auto frame=[&]{
                light.poll();
                stats=light.render(stage,poses,camera,w,h,stage.look,0,dst.buffer.idx);
            };
            light.cut();
            for(auto start=Clock::now();ms(start)<800;) frame(),bgfx::frame();
            if(pass<2){
                frame();
                Image image{w,h,dst.read()};
                if(bgfx::getCaps()->originBottomLeft)
                    for(int y=0;y<h/2;y++)
                        std::swap_ranges(image.pixels.begin()+y*w*4,image.pixels.begin()+(y+1)*w*4,image.pixels.end()-(y+1)*w*4);
                for(size_t i=3;i<image.pixels.size();i+=4) image.pixels[i]=255;
                savePng(image,out/(on?"After.png":"Before.png"));
                if(!on) before=image.pixels;
                else {
                    size_t changes=0;
                    for(size_t i=0;i<before.size();i+=4) changes+=std::abs(int(before[i])-image.pixels[i])>16;
                    print("changed red pixels",changes);
                    CHECK(changes>1000 && changes<w*h/5);
                }
            }
            std::vector<double> gpu,cpu,whole;
            for(int i=0;i<300;i++){
                auto start=Clock::now();
                frame();
                cpu.push_back(ms(start));
                bgfx::frame();
                whole.push_back(ms(start));
                auto st=bgfx::getStats();
                gpu.push_back(1000.*(st->gpuTimeEnd-st->gpuTimeBegin)/st->gpuTimerFreq);
            }
            if(!on) baseDraws=stats.draws;
            else if(!bevel) CHECK(stats.draws==baseDraws+1);
            for(auto p:{&gpu,&cpu,&whole}) std::ranges::sort(*p);
            print(argv[1],on?"After":"Before","gpu",gpu[150],"cpu",cpu[150],"frame",whole[150],"p95",whole[285],"draws",stats.draws,"triangles",stats.triangles);
        }
    });
}
