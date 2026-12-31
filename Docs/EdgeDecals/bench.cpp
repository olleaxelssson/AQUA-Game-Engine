// EdgeBench d3d11 Runtime/shaders build/edges/images
#include "window.hpp"
#include <engine/edgedecals.hpp>
#include <engine/flat.hpp>
#include <engine/bevel.hpp>
#include <engine/fracture.hpp>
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

static Level masonry(bool steps, float damage, bool stone) {
    auto l=sample();
    l.objects.erase(l.objects.begin());
    l.sun={-.65f,1,-.38f};
    l.sunlight=3.8f;
    l.ambient=.46f;
    for(int j=0;j<(steps?5:1);j++){
        int id=int(l.objects.size());
        auto& o=l.objects.emplace_back();
        o.name="Limestone "+std::to_string(j);
        if(steps) o.transform={{0,.11f*(j+1),.38f*j},{},{3.2f,.22f*(j+1),.38f}};
        else o.transform={{0,1.1f,0},{},{1.35f,2.2f,1.35f}};
        o.material.color=0xb6a897;
        o.material.metallic=0;
        o.material.roughness=.86f;
        o.material.uneven=.22f;
        auto strips=edgeDecals(readModel("@box"),l.matrices()[id],id,
            {.width=steps?.112f:.55f,.opacity=.96f,.breakup=.84f,.color=0x796c61});
        for(auto& child:strips){
            auto p=child.transform.position;
            if(steps && !(p.y>.49f && p.z<-.49f)) continue;
            if(!steps && !(p.z<-.49f && (p.x>.49f || p.y>.49f))) continue;
            if(!steps && p.y>.49f){
                child.transform.position.x=0;
                child.transform.scale.x=1;
                child.transform.scale.y*=.62f;
                child.transform.scale.z*=.62f;
            }
            auto& v=child.components[0].values;
            v["seed"]=float((p.y>.49f?33:17)+j*31);
            v["spall"]=stone?1.f:0.f;
            v["damage"]=damage;
            v["rounding"]=.18f;
            v["parallax"]=.65f;
            l.objects.push_back(std::move(child));
        }
    }
    return l;
}

static int stoneTest(char** argv, const fs::path& out){
    bool fracture=std::string(argv[4])=="fracture";
    // A repeatable, slightly porous limestone finish, shared by every variant.
    Image surface{768,768,{}};
    unsigned state=1729;
    for(int i=0;i<surface.width*surface.height;i++){
        state=state*1664525u+1013904223u;
        int grain=int(state>>24);
        auto shade=uint8_t(grain<8?90+grain*10:181+grain/5);
        surface.pixels.insert(surface.pixels.end(),{shade,shade,shade,255});
    }
    savePng(surface,out/"Limestone.png");
    return withGraphics(argv[1],[&]{
        constexpr int w=1280,h=720;
        Jobs jobs{};
        Target dst{w,h};
        Lighting light(argv[2]);
        for(bool steps:{false,true}){
            Camera cam=steps?Camera{.eye={1.6f,1.75f,-2.1f},.target={0,.57f,.6f},.fov=36}:
                Camera{.eye={1.47f,2.74f,-2.02f},.target={.39f,1.85f,-.53f},.fov=34};
            Picture first;
            for(int i=0;i<4;i++){
                float amount=std::array{.55f,.27f,.55f,.84f}[i];
                if(fracture) amount=steps?.69f:.78f;
                auto stage=masonry(steps,amount,fracture || i!=0);
                CHECK(stage.objects.size()==(steps?11:4));
                auto name=std::string(steps?"Steps":"Pier")+std::array{"Paint","Light","Stone","Heavy"}[i];
                if(fracture){
                    name=std::string(steps?"Steps":"Pier")+std::array{"Before","After","Alternate","Control"}[i];
                    if(i==1 || i==2){
                        for(auto& child:stage.objects) for(auto& c:child.components)
                            if(c.type=="Decal") c.values["fractured"]=1;
                        for(size_t j=1;j<stage.objects.size();j++){
                            auto& o=stage.objects[j];
                            if(o.parent>=0) continue;
                            auto start=Clock::now();
                            auto broken=fractureMesh(readModel(o.model),stage,int(j),steps?.076f:.34f,i==1?7:29);
                            auto elapsed=ms(start);
                            using Point=std::array<float,3>;
                            auto key=[](Vec3 p)->Point{return {p.x,p.y,p.z};};
                            std::map<std::pair<Point,Point>,int> counts;
                            float retreat=0;
                            for(size_t k=0;k<broken.size();k+=3) for(int r=0;r<3;r++){
                                auto& v=broken[k+r];
                                auto p=v.pos;
                                CHECK(std::abs(length(v.normal)-1)<1e-4f);
                                ++counts[std::minmax(key(p),key(broken[k+(r+1)%3].pos))];
                                auto scale=o.transform.scale;
                                retreat=std::max(retreat,std::min({(.5f-std::abs(p.x))*scale.x,(.5f-std::abs(p.y))*scale.y,(.5f-std::abs(p.z))*scale.z}));
                            }
                            for(auto& e:counts) CHECK(e.second==2);
                            CHECK(retreat>.001f);
                            print(name,j,"bake ms",elapsed,"inset m",retreat,"triangles",broken.size()/3);
                            auto path=fs::absolute(out)/(name+std::to_string(j)+"-"+std::to_string(Clock::now().time_since_epoch().count())+".vpaint");
                            savePaint(path,broken);
                            o.model=path.string();
                        }
                    }
                }
                for(size_t j=1;j<stage.objects.size();++j)
                    if(stage.objects[j].parent<0)
                        stage.objects[j].material.texture=fs::absolute(out/"Limestone.png").string();
                stage.save(out/(name+".level"));
                if(fracture) stage=Level::load(out/(name+".level"));
                light.prepare(stage,jobs);
                auto poses=stage.matrices();
                light.cut();
                Stats stats;
                auto frame=[&]{light.poll();stats=light.render(stage,poses,cam,w,h,stage.look,0,dst.buffer.idx);};
                for(auto start=Clock::now();ms(start)<500;) frame(),bgfx::frame();
                frame();
                Image image{w,h,dst.read()};
                if(bgfx::getCaps()->originBottomLeft)
                    for(int y=0;y<h/2;y++)
                        std::swap_ranges(image.pixels.begin()+y*w*4,image.pixels.begin()+(y+1)*w*4,image.pixels.end()-(y+1)*w*4);
                for(size_t p=3;p<image.pixels.size();p+=4) image.pixels[p]=255;
                savePng(image,out/(name+".png"));
                if(!i) first=image.pixels;
                else {
                    size_t changes=0;
                    for(size_t p=0;p<first.size();p+=4) changes+=std::abs(int(first[p])-image.pixels[p])>12;
                    if(!fracture || i!=3) CHECK(changes>500);
                }
                std::vector<double> gpu;
                for(int k=0;k<180;k++){
                    frame();bgfx::frame();
                    auto st=bgfx::getStats();
                    gpu.push_back(1000.*(st->gpuTimeEnd-st->gpuTimeBegin)/st->gpuTimerFreq);
                }
                std::ranges::sort(gpu);
                print(argv[1],name,"gpu ms",gpu[90],"draws",stats.draws,"triangles",stats.triangles);
            }
        }
    });
}

int main(int argc, char** argv) {
    if(argc==5 && (std::string(argv[4])=="stone" || std::string(argv[4])=="fracture")){
        fs::create_directories(argv[3]);
        return stoneTest(argv,argv[3]);
    }
    bool relief=argc==5 && std::string(argv[4])=="relief";
    bool bevel=relief || argc==5 && std::string(argv[4])=="bevel";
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
        constexpr int sequence[]{0,1,2,2,1,0,3,4,5};
        const char* names[]{"Before","Shader","After","Clean","Heavy","NoParallax"};
        for(int pass=0;pass<(relief?9:4);pass++){
            bool on=pass==1 || pass==2;
            int mode=relief?sequence[pass]:on?2:0;
            auto stage=mode==2?loaded:bevel?sharp:sample();
            if(relief && mode!=0 && mode!=2){
                for(auto& obj:stage.objects) for(auto& c:obj.components) if(c.type=="Decal"){
                    c.values["rounding"]=.55f;
                    c.values["damage"]=mode==3?0.f:mode==4?1.f:.5f;
                    c.values["parallax"]=mode==5?0.f:.45f;
                }
                if(pass==1){
                    stage.save(out/"Shader.level");
                    stage=Level::load(out/"Shader.level");
                    CHECK(stage.objects[0].model=="@box");
                    CHECK(valueOf(*findComponent(stage.objects.back(),"Decal"),"parallax",0)>.44f);
                }
            }
            light.prepare(stage,jobs);
            auto poses=stage.matrices();
            Stats stats;
            auto frame=[&]{
                light.poll();
                stats=light.render(stage,poses,camera,w,h,stage.look,0,dst.buffer.idx);
            };
            light.cut();
            for(auto start=Clock::now();ms(start)<800;) frame(),bgfx::frame();
            if(relief?(pass<3 || pass>=6):pass<2){
                frame();
                Image image{w,h,dst.read()};
                if(bgfx::getCaps()->originBottomLeft)
                    for(int y=0;y<h/2;y++)
                        std::swap_ranges(image.pixels.begin()+y*w*4,image.pixels.begin()+(y+1)*w*4,image.pixels.end()-(y+1)*w*4);
                for(size_t i=3;i<image.pixels.size();i+=4) image.pixels[i]=255;
                savePng(image,out/(std::string(names[mode])+".png"));
                if(!mode) before=image.pixels;
                else {
                    size_t changes=0;
                    for(size_t i=0;i<before.size();i+=4) changes+=std::abs(int(before[i])-image.pixels[i])>16;
                    print("changed red pixels",changes);
                    CHECK(changes>1000 && changes<w*h/5);
                }
            }
            if(relief && mode!=2) CHECK(stats.triangles==24 && stats.draws==8);
            if(relief && pass>=6) continue;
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
            print(argv[1],names[mode],"gpu",gpu[150],"cpu",cpu[150],"frame",whole[150],"p95",whole[285],"draws",stats.draws,"triangles",stats.triangles);
        }
    });
}
