// ForestGpuBench d3d11 old/shaders Runtime/shaders output frames ABBA [profile]
#include "window.hpp"
#include <algorithm>
#include <chrono>
#include <set>
#include <map>
#include <cmath>

int main(int argc, char** argv) {
    if (argc < 7) return 1;
    const int frames=std::stoi(argv[5]);
    const bool profile=argc>7;
    const fs::path out=argv[4];
    fs::create_directories(out);
    std::ofstream csv(out/"frames.csv");
    csv<<"block,version,width,frame,gpu_ms,draws,triangles\n";
    return withGraphics(argv[1],[&]{
        if(profile) bgfx::setDebug(BGFX_DEBUG_PROFILER);
        auto level=Level::load("Runtime/assets/Forest.level");
        auto poses=level.matrices();
        Jobs jobs;
        int block=0;
        for(char version:std::string(argv[6])){
            CHECK(version=='A' || version=='B');
            Lighting light(argv[version=='A'?2:3]);
            light.prepare(level,jobs);
            PostSettings post;
            Camera camera{.eye={0,7,-13},.target={0,3,25},.farPlane=900};
            for(int w:{1920,2560,3840}){
                uint16_t h=uint16_t(w*9/16);
                Target target(uint16_t(w),h);
                auto draw=[&](int i){
                    light.poll();
                    camera.eye.x=8*std::sin(i*.025f);
                    return light.render(level,poses,camera,uint16_t(w),h,post,0,target.buffer.idx);
                };
                light.cut();
                for(int i=0;i<48;i++) draw(i-48),bgfx::frame();
                if(!frames){
                    for(int i:{0,32,63,94,126}){
                        light.cut();
                        for(int j=3;j>0;j--) draw(i-j),bgfx::frame();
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
                            for(size_t p=0;p<pixels.size();p+=4){
                                int delta=0;
                                for(int c=0;c<4;c++) delta=std::max(delta,std::abs(int(pixels[p+c])-before[p+c]));
                                changed+=delta!=0;
                                worst=std::max(worst,delta);
                            }
                            print("compare",tag,changed,worst,counts.draws,counts.triangles);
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
                auto start=std::chrono::steady_clock::now();
                for(int i=0;i<frames;i++){
                    auto counts=draw(i);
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
                for(auto& [name,a]:series){
                    std::ranges::sort(a);
                    print(name,a.size(),a[a.size()/2],a[a.size()*95/100]);
                }
                csv.flush();
            }
            block++;
        }
    });
}
