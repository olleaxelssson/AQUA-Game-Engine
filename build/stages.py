from pathlib import Path
p=Path("Studio/flux.hpp")
s=Path("build/before-campaign/flux.hpp").read_text(encoding="utf-8-sig").replace('inline Level fluxRun()','inline Level fluxRun(int theme=0)')
s=s.replace('    auto& orb =','''    if(theme==1){scene.horizon=0xff9949;scene.zenith=0x5c235b;ice={4,.95f,.05f};pink={1,.12f,3};}
    if(theme==2){scene.horizon=0x37a6b0;scene.zenith=0x040626;ice={.1f,3,.8f};pink={.15f,1,4};}
    if(theme==3){scene.horizon=0x9445ff;scene.zenith=0x090021;ice={2.2f,.04f,4};pink={.08f,2,4};}
    auto& orb =''')
s=s.replace('    orb.cast = true;', '''    orb.cast = true;
    if(theme){orb.driveSpeed=11+theme;orb.response=16+theme;}''')
s=s.replace('            lane.material.metallic', '''            if(theme)lane.material.color=theme==1?0x482d42:theme==2?0x102f41:0x241740;
            lane.material.metallic''')
a=s.index('    for (int i = 0; i < 6; ++i)')
b=s.index('        auto& gem',a)
s=s[:a]+'''    const int routes[4][9]={{0,-1,1,0,1,-1},{1,0,-1,0,1,-1,0},{-1,1,0,-1,1,-1,0,1},{0,1,-1,1,0,-1,1,-1,0}};
    for(int i=0;i<6+theme;++i){
        float x=4.f*routes[theme][i],z=9+65.f*i/(5+theme);
''' + s[b:]
s=s.replace('            box("Tower",', '''            if(theme==1){
                auto& rock=box("Basalt",{x,-1,z},{5,h+5,5},i%2?0x933b32:0x542639);
                rock.transform.rotation.z=side*.19f;
                box("Magma seam",{x-side*1.7f,h*.38f,z-2.52f},{.18f,h*.62f,.1f},0xffffff,ice);
                continue;
            }
            if(theme==2){
                auto& shard=box("Glacier",{x,-1,z},{3,h+7,3},0x246783,{.015f,.22f,.33f});
                shard.transform.rotation={.35f,.48f,side*.44f};
                box("Floating light",{x,h*.65f,z},{1.4f,1.4f,1.4f},0xffffff,ice).model="@sphere";
                continue;
            }
            if(theme==3){
                for(int k=0;k<4;++k){
                    auto& block=box("Orbit",{x,h*.32f-4+k*2.35f,z},{2.5f,.64f,2.5f},0x401171,k==3?ice:Color{.14f,.02f,.35f});
                    block.transform.rotation={.12f,.4f*k,.22f};
                }
                continue;
            }
            box("Tower",''')
p.write_text(s)

