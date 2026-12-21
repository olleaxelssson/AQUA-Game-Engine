from pathlib import Path
p=Path("Studio/check.hpp")
s=p.read_text().replace('    float marbleX=0, marbleZ=0;', '''    float marbleX=0, marbleZ=0, targetX=0;
    int clearedAt=0, stage=0;
    bool won=false;''')
a=s.index('        if(campaign){')
b=s.index('        if(course){',a)
s=s[:a]+'''        if(campaign){
            using K=entry::Key;
            click(10,"next choice");
            click(25,"launch run");
            // Drive straight into a fence. Retry, pause, return to menu and wrap back to stage one.
            inputSetKeyState(K::KeyR,0,frame==112);
            inputSetKeyState(K::KeyP,0,frame==118 || frame==130);
            inputSetKeyState(K::KeyM,0,frame==140);
            click(150,"previous choice");
            click(162,"launch run");
            if(won && !clearedAt)clearedAt=frame;
            if(!won)clearedAt=0;
            if(clearedAt && stage<3)click(clearedAt+10,"next course");
            float dx=targetX-marbleX;
            bool drive=frame>=175 && !won;
            inputSetKeyState(K::KeyW,0,(frame>40 && frame<100) || (drive && std::abs(dx)<3.8f));
            inputSetKeyState(K::KeyA,0,drive && dx<-.54f);
            inputSetKeyState(K::KeyD,0,drive && dx>.54f);
            return;
        }
'''+s[b:]
p.write_text(s)
p=Path("Studio/game.inl")
s=p.read_text().replace('            check.marbleZ = p[14];','''            check.marbleZ = p[14];
            if(check.campaign){
                check.stage=stageIndex;
                check.won=run.state==Course::State::Finished;
                // Steer only via keyboard input. Read the next lane from the course's actual geometry.
                for(auto& obj:run.display.objects)
                    if(obj.role==GameRole::Pickup && obj.transform.position.z+1.4f>p[14]){
                        check.targetX=obj.transform.position.x;
                        break;
                    }
            }''')
p.write_text(s)
p=Path("Studio/campaign.inl")
s=p.read_text().replace('        next|=button(">"','        check.mark("previous choice");\n        next|=button(">"')
s=s.replace('        if(!assetsOpen)return;', '        if(!assetsOpen)return;')
s=s.replace('        auto& stage=campaign.stages[menuChoice];','        auto& stage=campaign.stages[menuChoice];')
s=s.replace('        if(!menu)cue(arcade::Start);','        if(!menu)cue(arcade::Start);')
p.write_text(s)

