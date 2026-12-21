from pathlib import Path
def base(f):return Path('build/before-game/'+f).read_text(encoding="utf-8-sig")
s=base("main.cpp").replace('#include "check.hpp"','#include "check.hpp"\n#include "flux.hpp"').replace('#include "tools.inl"','#include "game.inl"\n#include "tools.inl"')
s=s.replace('        bool hubTest = false;', '        bool hubTest = false, autoPlay=false;').replace('            hubTest |= arg == "--hub";','''            hubTest |= arg == "--hub";
            autoPlay |= arg=="--play";
            check.course |= check.enabled && arg=="--course-check";''')
s=s.replace('        applyScale();\n        timer.reset();','''        applyScale();
        if(autoPlay && project && playable() && recovery.empty()){
            try{startCourse();}catch(const std::exception& e){message=e.what();}
        }
        timer.reset();''')
s=s.replace('            auto target = fs::path(projectLocation)','''            ui::SameLine();
            ui::RadioButton("Time trial",&starterTemplate,2);
            check.mark("time trial");
            auto target = fs::path(projectLocation)''')
s=s.replace('                    createProject(target, projectName, starterTemplate == 1, engineRoot / "Runtime/assets");','''                    auto created=createProject(target, projectName, starterTemplate == 1, engineRoot / "Runtime/assets");
                    if(starterTemplate==2)fluxRun().save(created.folder/created.level);''')
s=s.replace('                ui::Checkbox("Visible", &o.visible);','                rolePicker(o);\n                ui::Checkbox("Visible", &o.visible);')
s=s.replace('        if(roadOpen){','''        if(course && stopCourse)togglePlay();
        if(course){
            window.m_dropFile.clear();
            courseFrame();
            imguiEndFrame();
            bgfx::frame();
            return true;
        }
        if(roadOpen){''')
s=s.replace('        if (sim && !paused)\n            clock.advance','        if (sim && !paused && !course)\n            clock.advance')
s=s.replace('        project = next;', '        project = next;\n        bestTime=0;')
s=s.replace('        message = "Opened project " + next.name;', '''        if(playable()){
            angle=0; elevation=.38f; distance=12; camera.target={0,1,3};
        }
        message = "Opened project " + next.name;''')
s=s.replace('                    if (o.parent < 0 && !o.model.empty()) {','                    if (o.role==GameRole::None && o.parent < 0 && !o.model.empty()) {')
s=s.replace('                    if (o.body == Body::None &&','                    if(o.role!=GameRole::None)ui::TextWrapped("Gameplay role sets the body and trigger. Choose None to edit them.");\n                    if (o.body == Body::None &&')
Path("Studio/main.cpp").write_text(s)
s=base('workspace.inl').replace('            sim.reset();\n            paused = false;','            sim.reset();\n            course.reset();\n            stopCourse=false;\n            paused = false;').replace('        } else {\n            sim.emplace(level);','        } else if(playable()){\n            startCourse();\n        } else {\n            sim.emplace(level);')
Path('Studio/workspace.inl').write_text(s)
s=base('check.hpp').replace('    int frame = 0;', '    int frame = 0;\n    bool course=false;')
s=s.replace('        if (hub) {','''        if(course){
            click(5,"new project");
            if(frame>=12 && frame<20){
                const uint8_t c[4]={uint8_t("Flux Run"[frame-12]),0,0,0};
                inputChar(1,c);
            }
            click(24,"time trial");
            click(33,"create project");
            click(56,"Save");
            click(69,"Play");
            using K=entry::Key;
            inputSetKeyState(K::KeyW,0,frame>=120);
            inputSetKeyState(K::KeyR,0,frame==290);
            inputSetKeyState(K::KeyA,0,false);
            inputSetKeyState(K::KeyD,0,false);
            return;
        }
        if (hub) {''',1)
Path('Studio/check.hpp').write_text(s)
