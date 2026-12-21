from pathlib import Path
p=Path("Runtime/include/engine/studio.hpp")
s=p.read_text().replace('    GameRole role = GameRole::None;', '    GameRole role = GameRole::None;\n    float driveSpeed = 10, response = 11;')
p.write_text(s)
p=Path("Runtime/src/assets.cpp")
s=p.read_text().replace('        if (o.layer > 15', '''        if (o.role == GameRole::Player && !(o.driveSpeed >= 1 && o.driveSpeed <= 30 && o.response >= 1 && o.response <= 40))
            throw std::runtime_error("Invalid player handling");
        if (o.layer > 15''').replace('        if (game) f << " " << int(o.role);','''        if (game) f << " " << int(o.role);
        if (o.role == GameRole::Player) f << " " << o.driveSpeed << " " << o.response;''').replace('                o.role = GameRole(role);','''                o.role = GameRole(role);
                if (o.role == GameRole::Player && !(f >> o.driveSpeed >> o.response))
                    throw std::runtime_error("Missing player handling");''')
p.write_text(s)
p=Path('Runtime/include/engine/course.hpp')
s=p.read_text(encoding="utf-8-sig").replace('                total += o.role == GameRole::Pickup;','''                if (o.role==GameRole::Pickup && !o.visible)
                    throw std::runtime_error("Make this pickup visible: " + o.name);
                total += o.role == GameRole::Pickup;''').replace('float speed = 10.f/','float speed = display.objects[player].driveSpeed/').replace('dt*11.f','dt*display.objects[player].response')
p.write_text(s)
p=Path("Studio/game.inl")
s=p.read_text(encoding="utf-8-sig").replace('    float bestTime=0;','''    float bestTime=0;
    std::string bestScene;''').replace('    }\n    void startCourse(){','''        if(o.role==GameRole::Player){
            if(ui::SmallButton("Cruise")){history(level);o.driveSpeed=8;o.response=9;}
            ui::SameLine();
            if(ui::SmallButton("Arcade")){history(level);o.driveSpeed=12;o.response=17;}
            check.mark("arcade");
            ui::SameLine();
            if(ui::SmallButton("Pro")){history(level);o.driveSpeed=16;o.response=23;}
            ui::SliderFloat("##speed",&o.driveSpeed,1,30,"Speed  %.1f m/s",ImGuiSliderFlags_AlwaysClamp);changed();
            ui::SliderFloat("##gain",&o.response,1,40,"Response  %.1f",ImGuiSliderFlags_AlwaysClamp);changed();
        }
    }
    void startCourse(){
        if(bestScene!=file){bestScene=file;bestTime=0;}''')
s=s.replace('        if(ui::IsKeyPressed(ImGuiKey_R,false))startCourse();','        if(ui::IsKeyPressed(ImGuiKey_R,false))startCourse();')
s=s.replace('        if(ui::IsKeyPressed(ImGuiKey_P,false))paused=!paused;','        if(ui::IsKeyPressed(ImGuiKey_P,false) && !run.over())paused=!paused;')
s=s.replace('        run.check(p[13]);','''        run.check(p[13]);
        if(check.course){check.marbleX=p[12];check.marbleZ=p[14];}''')
s=s.replace('            float y=h*.21f;','            float y=ready&&!paused?h*.055f:h*.24f;')
s=s.replace('            label(w*.5f,y+14*s,43,lost?red:mint,heading,true);','''            auto fs=std::min(43.f,430.f/std::max(1.f,ui::GetFont()->CalcTextSizeA(1.f,FLT_MAX,0,heading).x));
            label(w*.5f,y+14*s,fs,lost?red:mint,heading,true);''')
s=s.replace('        ui::SetNextWindowPos({w*.5f,h-14*s}', '''        if(!ready && !run.over() && !paused){
            auto v=sim->velocity(run.player);
            float speed=std::hypot(v.x,v.z);
            panel(22*s,h-76*s,176,54);
            label(37*s,h-68*s,19,white,std::format("{:.1f} m/s",speed));
            float fraction=std::min(1.f,speed/run.display.objects[run.player].driveSpeed);
            draw->AddRectFilled({37*s,h-39*s},{183*s,h-34*s},IM_COL32(57,62,93,255),2);
            draw->AddRectFilled({37*s,h-39*s},{(37+146*fraction)*s,h-34*s},mint,2);
        }
        ui::SetNextWindowPos({w*.5f,h-14*s}''')
s=s.replace('        if(ui::Button(paused?"Resume  P":"Pause  P"))paused=!paused;','''        ui::BeginDisabled(run.over());
        if(ui::Button(paused?"Resume  P":"Pause  P"))paused=!paused;
        ui::EndDisabled();''')
p.write_text(s)
p=Path('Studio/check.hpp')
s=p.read_text().replace('    bool course=false;', '    bool course=false;\n    float marbleX=0, marbleZ=0;')
s=s.replace('            click(56,"Save");','            click(47,"arcade");\n            click(56,"Save");')
s=s.replace('            inputSetKeyState(K::KeyW,0,frame>=120);','''            // Try straight ahead, then retry with keyboard steering toward each gap.
            float target=marbleZ<10.5f?0.f:marbleZ<23.5f?-4.f:marbleZ<36.5f?4.f:marbleZ<49.5f?0.f:marbleZ<62.5f?4.f:-4.f;
            bool steer=frame>300 && frame<910;
            float dx=target-marbleX;
            inputSetKeyState(K::KeyW,0,frame>=120 && frame<910 && (!steer || std::abs(dx)<6.f));
            inputSetKeyState(K::KeyP,0,frame==330 || frame==350);''').replace('inputSetKeyState(K::KeyA,0,false);','inputSetKeyState(K::KeyA,0,steer && dx<-.55f);').replace('inputSetKeyState(K::KeyD,0,false);','inputSetKeyState(K::KeyD,0,steer && dx>.55f);\n            click(920,"game stop");')
p.write_text(s)
p=Path('Studio/main.cpp')
s=p.read_text().replace('        if(check.enabled && check.frame==520)','''        if(check.course && check.frame==930 && !sim && !level.objects.empty())
            std::ofstream(engineRoot/"course-return.log")<<level.objects.front().driveSpeed<<" "<<level.objects.front().transform.position.z<<" "<<dirty()<<"\\n";
        if(check.enabled && check.frame==520)''')
p.write_text(s)

