from pathlib import Path
p=Path("Studio/check.hpp")
s=p.read_text().replace('    bool director=false;','    bool director=false,recoveryTest=false;')
s=s.replace('            float dx = targetX - marbleX;','''            if(recoveryTest && frame>=350 && frame<=450){
                inputSetKeyState(K::KeyW,0,false);
                inputSetKeyState(K::KeyD,0,frame<401);
                inputSetKeyState(K::KeyA,0,false);
                inputSetKeyState(K::KeyC,0,frame==444);
                return;
            }
            float dx = targetX - marbleX;''',1)
p.write_text(s)
p=Path("Studio/main.cpp")
s=p.read_text().replace('            check.director |=','            check.recoveryTest |= check.enabled && arg=="--recovery-check";\n            check.director |=')
s=s.replace('if(o.role!=GameRole::None)ui::TextWrapped("Gameplay role sets the body and trigger. Choose None to edit them.");', 'if(o.role!=GameRole::None)ui::TextWrapped("Gameplay roles manage collision settings. Select None to edit the body.");')
p.write_text(s)
p=Path("Studio/game.inl")
s=p.read_text().replace('        sim.emplace(playSource);','        createRunWorld(next);').replace('        sim.emplace(course->display);','        createRunWorld(*course);')
s=s.replace('    void restartCourse() {','''    void createRunWorld(const Course& run){
        Level initial=run.display;
        for(auto i:run.sweepers)
            initial.objects[i].transform.position=sweepPosition(run.display.objects[i],run.elapsed);
        sim.emplace(initial);
    }
    void restartCourse() {''')
s=s.replace('        if(run.events!=beforeEvents)cue(arcade::Select);','''        if(check.campaign && (run.events!=beforeEvents || beforeState!=run.state || check.frame%10==0))
            std::ofstream(engineRoot/"playback.log",std::ios::app)<<check.frame<<" "<<stageIndex<<" "<<int(run.state)<<" "<<run.collected<<" "<<p[14]<<" "<<run.elapsed<<" "<<run.shieldLeft<<" "<<run.boostLeft<<" "<<run.notice<<"\\n";
        if(run.events!=beforeEvents)cue(arcade::Select);''')
s=s.replace('            if(run.noticeLeft>0)label(w*.5f,122*s,21,mint,run.notice,true);','''            if(run.noticeLeft>0 && !run.flash){
                panel(w*.5f-149*s,32*s,298,38);
                label(w*.5f,39*s,20,mint,run.notice,true);
            }''')
s=s.replace('        } else if (run.atFinish || run.flash > 0)\n            label(w * .5f, 84 * s, 25, amber, run.atFinish ? "Collect the remaining cores" : "+1  CORE", true);','''        } else if (run.atFinish || run.flash > 0){
            panel(w*.5f-150*s,32*s,300,38);
            label(w*.5f,39*s,20,amber,run.atFinish?"Collect the remaining cores":"+1  CORE",true);
        }''')
s=s.replace('        if(!ready && !paused && !run.over()){','''        if(ready && !run.sweepers.empty() && !paused){
            panel(w*.5f-213*s,h-112*s,426,37);
            label(w*.5f,h-103*s,16,white,"Blue shield     /     Green boost     /     Cyan checkpoint",true);
        }
        if(!ready && !paused && !run.over()){''')
p.write_text(s)
p=Path("Studio/director.inl")
s=p.read_text(encoding="utf-8-sig").replace('    int scoreIndex=0,liveTrack=-1;', '''    int scoreIndex=0,liveTrack=-1;
    arcade::Score lastScore;
    float lastGain=-1;
    int failedTrack=-1;''')
s=s.replace('        liveTrack=-1;musicPaused=false;audition=false;', '''        liveTrack=-1;musicPaused=false;audition=false;
        failedTrack=-1;musicStatus.clear();''')
s=s.replace('            liveTrack=index;', '            lastScore=campaign.scores[index];lastGain=campaign.musicVolume;\n            liveTrack=index;')
s=s.replace('        }else musicStatus="Audio device unavailable";', '        }else {failedTrack=index;musicStatus="Audio device unavailable";}')
s=s.replace('        if(track!=liveTrack||audition)playMusic(track);','        if(track<0)failedTrack=-1;\n        if(track!=failedTrack && track!=liveTrack || audition || (track<0 && liveTrack>=0))playMusic(track);')
s=s.replace('        auto prev=score;','').replace('if(audition && (prev!=score || ui::IsItemDeactivatedAfterEdit()) && !ui::IsMouseDown(0))', 'if(audition && (lastScore!=score || lastGain!=campaign.musicVolume) && !ui::IsMouseDown(0))')
s=s.replace('        if(!campaign.musicEnabled && audition)silence();','        if(!campaign.musicEnabled && audition)silence();')
s=s.replace('            if(ui::Button(stage.name.c_str()))action=[this,i]{openScene(campaign.stages[i].path);};','            if(ui::Button(stage.name.c_str()))action=[this,i]{openScene(campaign.stages[i].path);motionPreview=motionPlaying=false;previewTime=0;};')
s=s.replace('        if(ui::Button("Reset")){motionPreview=motionPlaying=false;previewTime=0;}','        if(ui::Button("Reset")){motionPreview=motionPlaying=false;previewTime=0;}')
s=s.replace('            scene.objects.push_back(sweep);','''            scene.objects.push_back(sweep);
            Object rail;
            rail.name="Sweeper track";
            rail.transform.position={0,.028f,sweep.transform.position.z};
            rail.transform.scale={11.9f,.024f,.12f};rail.cast=false;
            rail.material.emissive={1.4f,.02f,.06f};scene.objects.push_back(rail);''')
s=s.replace('                Object pole;', '                Object pole;')
s=s.replace('            scene.objects.push_back(boost);','''            int padIndex=int(scene.objects.size());
            scene.objects.push_back(boost);
            for(float sign:{-1.f,1.f}){
                Object arrow;
                arrow.name="Boost chevron";arrow.parent=padIndex;arrow.cast=false;
                arrow.transform.position={sign*.15f,.6f,0};
                arrow.transform.rotation.y=sign*.83f;
                arrow.transform.scale={.43f,.12f,.1f};
                arrow.material.color=0x043332;
                scene.objects.push_back(arrow);
            }''')
p.write_text(s)

