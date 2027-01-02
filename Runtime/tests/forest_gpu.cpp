// ForestGpuBench d3d12 old/shaders Runtime/shaders output frames ABBA [profile|plain] [Saint-Barthelemy.level]
#include "window.hpp"
#include <engine/math.hpp>
#include <engine/flat.hpp>
#include <engine/surface.hpp>
#include <engine/world.hpp>
#include <engine/bounce.hpp>
#include <thread>
#include <algorithm>
#include <chrono>
#include <set>
#include <map>
#include <cmath>

int main(int argc, char** argv) {
    if (argc < 7) return 1;
    const int frames=std::stoi(argv[5]);
    const bool profile=argc>7 && std::string(argv[7])=="profile";
    const bool island=argc>8;
    const std::string route=argc>9?argv[9]:"moving";
    const fs::path out=argv[4];
    fs::create_directories(out);
    if (route == "land" && island) {
        auto level=Level::load(argv[8]);
        size_t tiles=0,plants=0,paths=0;
        std::array<size_t,4> painted{};
        std::set<std::string> layerFiles;
        size_t blended=0,varied=0;
        auto count=[&](const Level& part) {
            auto poses=part.matrices();
            std::vector<bool> visible;
            for(size_t i=0;i<part.objects.size();++i) {
                auto& o=part.objects[i];
                visible.push_back(o.visible && (o.parent<0 || visible[size_t(o.parent)]));
                if(!visible.back()) continue;
                if(o.cast && o.body!=Body::Dynamic && followsPath(o) && !findComponent(o,"River") &&
                   !findComponent(o,"Water") && !isHole(part,i) && !pathMesh(part,poses,i).empty()) ++paths;
                if(!o.terrain) continue;
                blended+=o.terrain->blend>0;
                for(auto& layer:o.terrain->layers) {
                    if(!layer.texture.empty()) layerFiles.insert(layer.texture);
                    varied+=layer.vary;
                }
                const auto& weights=o.terrain->weights;
                for(size_t j=0;j<weights.size();++j)
                    for(size_t k=0;k<4;++k) painted[k]+=weights[j][k]!=0;
                ++tiles;
                plants+=o.terrain->plants.size();
            }
        };
        count(level);
        print("parent tiles and plants",tiles,plants);
        print("parent generated paths",paths);
        print("painted points by layer",painted[0],painted[1],painted[2],painted[3]);
        tiles=plants=paths=0;
        for(auto& o:level.objects)
            if(auto* region=findComponent(o,"Region");region && !region->file.empty()) count(Level::load(region->file));
        print("region tiles and plants",tiles,plants);
        print("region generated paths",paths);
        print("distinct terrain textures, height-blended tiles, varied layers",layerFiles.size(),blended,varied);
        return 0;
    }
    if (route == "bake" && island) {
        auto level = Level::load(argv[8]);
        auto start = std::chrono::steady_clock::now();
        auto path = fs::absolute(out) / ("Scene-" + std::to_string(start.time_since_epoch().count()) + ".aqualight");
        auto volumes = bakeWorldLighting(level, path.string());
        print("volumes", volumes.size(), "seconds", std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count());
        applyWorldLighting(level, std::move(volumes));
        level.save(out/"Baked.level");
        return 0;
    }
    std::ofstream csv(out/"frames.csv");
    csv<<"block,version,width,frame,gpu_ms,draws,triangles\n";
    return withGraphics(argv[1],[&]{
        if(profile) bgfx::setDebug(BGFX_DEBUG_PROFILER);
        auto level=Level::load(island?argv[8]:"Runtime/assets/Forest.level");
        if(route=="stream"){
            Physics physics(level);
            Components parts(physics);
            Sounds sounds(level,false);
            Jobs jobs;
            Regions world(level,physics,parts,sounds,jobs);
            Lighting light(argv[3]);
            Vec3 start{178,1.45f,60};
            world.update(start,true);
            light.prepare(level,jobs);
            std::ofstream rows(out/"stream.csv");
            rows<<"step,x,z,sectors,waits,world_ms,request_ms,poll_ms,pending,changed\n";
            using Clock=std::chrono::steady_clock;
            auto ms=[](auto t){return std::chrono::duration<double,std::milli>(t).count();};
            // Follow the waterfront and return. Replay at 10 m/s, 60 simulated ticks/s.
            for(int i=0;i<frames;i++){
                float walk=std::min(i,frames-i)/60.f;
                Vec3 at{178-7*walk,1.45f,60+7*walk};
                auto t=Clock::now();
                bool changed=world.update(at);
                auto u=Clock::now();
                if(changed) light.request(level,jobs);
                auto v=Clock::now();
                auto pending=light.poll();
                auto end=Clock::now();
                rows<<i<<','<<at.x<<','<<at.z<<','<<world.loaded()<<','<<world.waits()<<','<<ms(u-t)<<','<<ms(v-u)<<','<<ms(end-v)<<','<<pending<<','<<changed<<'\n';
                bgfx::frame();
                std::this_thread::sleep_until(t+std::chrono::microseconds(16667));
            }
            print("sectors",world.loaded(),"waits",world.waits(),"pending",light.pending());
            return;
        }
        if(island){
            // Freeze the spawn sectors and omit gameplay, audio and physics.
            std::vector<std::pair<std::string,Vec3>> sectors;
            for(auto& o:level.objects) for(auto& c:o.components)
                if(c.type=="Region" && length(flat(o.transform.position-Vec3{178,1.45f,60}))<=c.values.at("distance")){
                    c.values["loaded"]=1; // Suppress the distant proxy, as Regions::shows does.
                    sectors.emplace_back(c.file,o.transform.position);
                }
            CHECK(!sectors.empty());
            for(auto& [file,offset]:sectors){
                auto part=Level::load(file);
                int start=int(level.objects.size());
                for(auto& o:part.objects){
                    if(o.parent<0) o.transform.position=o.transform.position+offset;
                    else o.parent+=start;
                    level.objects.push_back(std::move(o));
                }
            }
            print("sectors",sectors.size(),"objects",level.objects.size(),"exact",level.look.exact,"lively",level.look.lively);
        }
        auto poses=level.matrices();
        if(route=="probes") {
            Camera camera{.eye={178,3.2f,60},.target={215,3,20},.farPlane=4200};
            auto rooms=roomsOf(level,poses,camera.eye);
            auto it=std::ranges::find(rooms,naturalRoom,&Room::object);
            CHECK(it!=rooms.end());
            auto sky=buildEnvironment(level.environment,level.zenith,level.horizon,level.ground,level.turn);
            RoomFiles files;
            std::vector<float> last;
            for(int height:{1080,1080,1440,2160}) {
                auto room=*it;
                room.eye=camera.eye;
                room.pixelSlope=2*std::tan(camera.fov*3.14159265f/360)/height;
                auto start=std::chrono::steady_clock::now();
                auto result=lightRoom(room,level,poses,level.lights,sky,files);
                auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
                size_t changed=0,bytes=0;
                for(size_t k=0;k<last.size();++k) changed+=std::abs(last[k]-result.points[k])>1.e-6f;
                for(auto& [key,layer]:files.layers) bytes+=layer.image.pixels.size();
                print("live height, ms, textures, bytes, coefficients, changed",height,ms,files.layers.size(),bytes,result.points.size(),changed);
                CHECK(!files.layers.empty() && (last.empty() || (height==1080 ? !changed : changed>0)));
                last=std::move(result.points);
            }
            return;
        }
        Jobs jobs;
        int block=0;
        for(char version:std::string(argv[6])){
            CHECK(version=='A' || version=='B');
            // Release deferred mesh handles before loading another town.
            if(block) for(int i=0;i<4;i++) bgfx::frame();
            Lighting light(argv[version=='A'?2:3]);
            light.prepare(level,jobs);
            PostSettings post=island?level.look:PostSettings{};
            Camera camera{.eye={0,7,-13},.target={0,3,25},.farPlane=900};
            if(island) camera=Camera{.eye={178,3.2f,60},.target={215,3,20},.farPlane=4200};
            for(int w:{1920,2560,3840}){
                uint16_t h=uint16_t(w*9/16);
                Target target(uint16_t(w),h);
                auto draw=[&](int i){
                    light.poll();
                    if(route=="wind"){
                        Air air;
                        air.seconds=10.+i/60.;
                        air.breeze=4;
                        air.swayed=air.seconds;
                        light.air(air);
                    }
                    camera.eye.x=(route=="still" || route=="wind")?178.f:island?178+0.6f*std::sin(i*.025f):8*std::sin(i*.025f);
                    return light.render(level,poses,camera,uint16_t(w),h,post,0,target.buffer.idx);
                };
                light.cut();
                const int warmup=island && w==1920 ? 240 : 48;
                for(int i=-warmup;i<0;i++) draw(i),bgfx::frame();
                if(!frames){
                    for(int i:{0,32,63,94,126}){
                        light.cut();
                        for(int j=3;j>0;j--) draw(i-j),bgfx::frame();
                        if(route=="hold") for(int j=0;j<6;j++) draw(i),bgfx::frame();
                        auto counts=draw(i);
                        auto pixels=target.read();
                        if(bgfx::getCaps()->originBottomLeft)
                            for(int y=0;y<h/2;y++)
                                std::swap_ranges(pixels.begin()+y*w*4,pixels.begin()+(y+1)*w*4,pixels.end()-(y+1)*w*4);
                        auto tag=std::to_string(w)+"-"+std::to_string(i);
                        auto file=out/(tag+".rgba");
                        if(version=='A'){
                            std::ofstream raw(file,std::ios::binary);
                            raw.write(reinterpret_cast<char*>(pixels.data()),pixels.size());
                        }else{
                            Picture before(pixels.size());
                            std::ifstream raw(file,std::ios::binary);
                            CHECK(raw.read(reinterpret_cast<char*>(before.data()),before.size()));
                            size_t changed=0;
                            int worst=0;
                            uint64_t rgbError=0, overEight=0;
                            for(size_t p=0;p<pixels.size();p+=4){
                                int delta=0;
                                for(int c=0;c<4;c++){
                                    int error=std::abs(int(pixels[p+c])-before[p+c]);
                                    delta=std::max(delta,error);
                                    if(c<3) rgbError+=error;
                                    if(c==2 && delta>8) ++overEight;
                                }
                                changed+=delta!=0;
                                worst=std::max(worst,delta);
                            }
                            print("compare",tag,changed,worst,counts.draws,counts.triangles);
                            print("rgb",tag,double(rgbError)/(3.*w*h),overEight);
                        }
                        if(i==32){
                            for(size_t p=3;p<pixels.size();p+=4) pixels[p]=255;
                            savePng({w,h,std::move(pixels)},out/(std::string(1,version)+std::to_string(w)+".png"));
                        }
                    }
                    continue;
                }
                std::map<std::string,std::vector<double>> series;
                std::set<uint32_t> seen;
                std::vector<double> submit;
                auto start=std::chrono::steady_clock::now();
                for(int i=0;i<frames;i++){
                    const auto begin=std::chrono::steady_clock::now();
                    auto counts=draw(i);
                    submit.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count());
                    bgfx::frame();
                    auto& s=*bgfx::getStats();
                    if(s.gpuTimerFreq<=0 || s.gpuTimeEnd<=s.gpuTimeBegin || !seen.insert(s.gpuFrameNum).second) continue;
                    auto ms=[&](int64_t ticks){return 1000.*ticks/s.gpuTimerFreq;};
                    auto gpu=ms(s.gpuTimeEnd-s.gpuTimeBegin);
                    series["GPU"].push_back(gpu);
                    csv<<block<<','<<version<<','<<w<<','<<s.gpuFrameNum<<','<<gpu<<','<<counts.draws<<','<<counts.triangles<<'\n';
                    if(profile) for(int j=0;j<s.numViewStats;j++){
                        auto& v=s.viewStats[j];
                        if(v.gpuTimeEnd>v.gpuTimeBegin) series[v.name].push_back(ms(v.gpuTimeEnd-v.gpuTimeBegin));
                    }
                }
                double wall=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/frames;
                CHECK(!seen.empty());
                print("block",block,version,w,"wall",wall);
                series["CPU submit"]=std::move(submit);
                for(auto& [name,a]:series){
                    std::ranges::sort(a);
                    print(name,a.size(),a[a.size()/2],a[a.size()*95/100],a[a.size()*99/100]);
                }
                csv.flush();
            }
            block++;
        }
    }, std::string(argv[1])=="d3d12" ? &graphicsCallback(true) : nullptr);
}
