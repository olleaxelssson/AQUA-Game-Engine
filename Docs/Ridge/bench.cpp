// RidgeBench d3d11 Runtime/shaders build/ridge
#include "window.hpp"
#include <engine/math.hpp>
#include <engine/vertexpaint.hpp>
#include "../../Runtime/src/horizon.hpp"

using Clock=std::chrono::steady_clock;
static double elapsed(Clock::time_point from) { return std::chrono::duration<double,std::milli>(Clock::now()-from).count(); }
static Level scene(bool ridge, bool painted, const fs::path& out) {
    Level l;
    l.lights.clear();
    l.sun={-.7f,.8f,-.35f};
    l.look.adapt=0;
    auto t=std::make_shared<Terrain>(128,256.f);
    t->layers[0].color=0x92945e;
    if(ridge) for(int j=0;j<=128;++j) for(int i=0;i<=128;++i) {
        float x=i*2.f-128,z=j*2.f-128;
        float d=(z+27+6*std::sin(x*.07f))/14;
        t->heights[j*129+i]=(14+5*std::sin(x*.13f))*std::exp(-d*d);
    }
    Object ground;
    ground.model="@terrain";
    ground.terrain=t;
    ground.body=Body::Fixed;
    l.objects.push_back(ground);
    if(ridge) {
        for(int i=0;i<12000;i++) {
            Object o;
            o.cast=false;
            o.transform.position={float(i%150)-75,1.f,float(i/150)+3};
            o.transform.scale={.75f,i%683==0?95.f:2.f,.75f};
            o.material.color=i%683==0?0xc57942:0x394529;
            l.objects.push_back(o);
        }
        for(int i=-12;i<=12;i++) {
            Object tree;
            tree.model="@cone";
            float x=i*3.f,z=-29-6*std::sin(.07f*x);
            tree.transform.position={x,t->height(x,z)+1.4f,z};
            tree.transform.scale={2,5,2};
            tree.material.color=0x355438;
            l.objects.push_back(tree);
        }
    } else {
        auto mesh=readModel("@sphere");
        if(painted) {
            VertexBrush brush;
            brush.radius=.55f;
            brush.strength=1;
            brush.target[0]=.33f,brush.target[1]=.22f,brush.target[2]=.16f;
            auto pose=Transform{}.matrix();
            for(int i=0;i<16;++i)
                brush.dab(mesh,pose,{.35f*std::cos(i*.4f),-.38f,.35f*std::sin(i*.4f)},1);
            brush.radius=.47f;
            brush.target[0]=.41f,brush.target[1]=.57f,brush.target[2]=.21f;
            for(int i=0;i<13;++i)
                brush.dab(mesh,pose,{.25f*std::cos(i*.5f),.44f+.1f*std::sin(i*2.f),.25f*std::sin(i*.5f)},1);
            for(auto& v:mesh) if(v.color[3]!=255) throw std::runtime_error("Alpha mask failed");
        }
        auto file=fs::absolute(out/(painted?"Moss.vpaint":"Stone.vpaint"));
        if(!fs::exists(file)) savePaint(file,mesh);
        auto copy=readModel(file.string());
        if(copy.size()!=mesh.size() || std::memcmp(copy.data(),mesh.data(),mesh.size()*sizeof(LitVertex)))
            throw std::runtime_error("Mesh round trip failed");
        for(int i=0;i<9;++i) {
            Object o;
            o.model=file.string();
            float s=i==0?3.f:1.f+.6f*std::sin(float(i));
            o.transform.position={i==0?0.f:3.f*std::cos(i*.79f),.23f*s,i==0?0.f:1.75f*std::sin(i*.79f)};
            o.transform.scale={s*1.3f,s,s*.86f};
            o.transform.rotation={.13f,i*.7f,-.22f};
            o.material.color=0xbcb2a2;
            o.material.roughness=.91f;
            o.material.metallic=0;
            o.material.uneven=.7f;
            l.objects.push_back(o);
        }
    }
    return l;
}

static void checks() {
    Terrain t(32,64);
    for(int x=0;x<=32;x++) t.heights[16*33+x]=9;
    Camera cam{.eye={0,3,-20},.target={0,3,0}};
    auto pose=Transform{}.matrix();
    TerrainHorizon horizon;
    CHECK(horizon.build(t,pose,cam,0));
    CHECK(horizon.hides(0,1,16,1));
    CHECK(!horizon.hides(0,1,-10,1));
    CHECK(!horizon.hides(0,15,16,2));
    CHECK(!horizon.hides(0,1,16,40));
    t.holes.assign(t.heights.size(),0);
    t.holes[16*33+16]=1;
    CHECK(!TerrainHorizon{}.build(t,pose,cam,0));
    VertexBrush brush;
    brush.channel[1]=brush.channel[2]=false;
    brush.strength=1;
    brush.target[0]=0;
    std::vector<LitVertex> v(3);
    v[1].pos.x=2;
    CHECK(brush.dab(v,pose,{},1));
    CHECK(v[0].color[0]==0 && v[0].color[1]==255 && v[1].color[0]==255);
    CHECK(brush.dab(v,pose,{},1,true));
    CHECK(v[0].color[0]==255);
    v[2].color[0]=0;
    CHECK(brush.dab(v,pose,{},1,false,true));
    CHECK(v[2].color[0]==128);
    auto sphere=readModel("@sphere");
    auto start=Clock::now();
    for(int i=0;i<2000;i++)
        brush.dab(sphere,pose,{0,0,-.5f},1,(i%2)==0);
    print("brush",sphere.size(),"corners, ms/dab",elapsed(start)/2000);
}

int main(int argc,char** argv){
    if(argc<4) return 1;
    fs::path out=argv[3];
    fs::create_directories(out);
    return withGraphics(argv[1],[&]{
        constexpr int w=1920,h=1080;
        checks();
        Jobs jobs{};
        Target dst{w,h};
        for(bool ridge:{false,true}) for(int run:{0,1,2,3}){
            bool on=run==1||run==2;
            std::string name=std::string(ridge?"Ridge":"Paint")+(on?"After":"Before");
            auto l=scene(ridge,!ridge&&on,out);
            if(!ridge && run<2) {
                auto path=out/(name+".level");
                l.save(path);
                l=Level::load(path);
                CHECK(readModel(l.objects.at(1).model).size()==readModel("@sphere").size());
            }
            Camera cam=ridge?Camera{.eye={0,5,-70},.target={0,14,-27}}:Camera{.eye={1.2f,2.1f,-5.7f},.target={0,.9f,0}};
            Lighting light(argv[2]);
            light.horizon(ridge&&on);
            light.prepare(l,jobs);
            auto poses=l.matrices();
            Stats stats;
            auto frame=[&]{
                light.poll();
                stats=light.render(l,poses,cam,w,h,l.look,0,dst.buffer.idx);
            };
            for(auto start=Clock::now();elapsed(start)<1500;) frame(),bgfx::frame();
            if(run<2){
                light.cut();
                for(int i=0;i<48;i++) frame(),bgfx::frame();
                frame();
                Image image{w,h,dst.read()};
                for(size_t i=3;i<image.pixels.size();i+=4) image.pixels[i]=255;
                savePng(image,out/(name+".png"));
            }
            std::vector<double> gpu,cpu,whole;
            for(int i=0;i<360;i++) {
                auto start=Clock::now();
                frame();
                cpu.push_back(elapsed(start));
                bgfx::frame();
                whole.push_back(elapsed(start));
                auto st=bgfx::getStats();
                gpu.push_back(1000.*(st->gpuTimeEnd-st->gpuTimeBegin)/st->gpuTimerFreq);
            }
            for(auto p:{&gpu,&cpu,&whole}) std::ranges::sort(*p);
            print(name,run,"gpu",gpu[180],"cpu",cpu[180],"frame",whole[180],"p95",whole[342],"objects",stats.objects,"triangles",stats.triangles,"culled",stats.culled);
        }
    });
}
