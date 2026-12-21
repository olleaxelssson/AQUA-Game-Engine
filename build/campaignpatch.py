from pathlib import Path
def base(f):return Path('build/before-campaign/'+f).read_text(encoding='utf-8-sig')
def write(f,s):Path('Studio/'+f).write_text(s,encoding='utf-8')
s=base('main.cpp').replace('namespace {\\nLevel starter()', 'namespace {\\nLevel starter()')
s=s.replace('namespace fs = std::filesystem;','namespace fs = std::filesystem;\n#include "campaign.hpp"')
s=s.replace('#include "game.inl"','#include "campaign.inl"\n#include "game.inl"')
s=s.replace('        project = next;', '        project = next;\n        readCampaign();')
s=s.replace('        assetPanel();','        assetPanel();\n        campaignEditor();')
s=s.replace('check.course |= check.enabled && arg=="--course-check";','''check.course |= check.enabled && arg=="--course-check";
            check.campaign |= check.enabled && arg=="--campaign-check";
            check.author |= check.enabled && arg=="--campaign-author";''')
s=s.replace('autoPlay && project && playable()', 'autoPlay && project && (playable() || campaign.menu)').replace('try{startCourse();}','try{beginCampaign();}')
s=s.replace('if(check.enabled && !check.course && check.frame==','if(check.enabled && !check.course && !check.campaign && check.frame==')
write('main.cpp',s)
s=base('workspace.inl').replace('            course.reset();','''            if(course){
                course.reset();
                playSource={};
                pendingStage=stageIndex=-1;
                menuOpen=false;
                gpu->request(level,jobs);
            }''').replace('else if(playable())','else if(playable() || campaign.menu)').replace('            startCourse();','            beginCampaign();')
s=s.replace('        addCommand("Asset inspector"', '        if(project && !sim)addCommand("Campaign and sound","",[this]{campaignOpen=true;});\n        addCommand("Asset inspector"')
write('workspace.inl',s)
s=base('tools.inl').replace('            if (ui::MenuItem("Highland driving"', '''            if(ui::MenuItem("Campaign and sound",nullptr,campaignOpen,project.has_value()&&!sim))campaignOpen=!campaignOpen;
            check.mark("campaign");
            if (ui::MenuItem("Highland driving"''')
write('tools.inl',s)
write('Studio.cmake',base('Studio.cmake').replace('comdlg32 shell32 ole32','comdlg32 shell32 ole32 winmm'))
s=base('game.inl')
i=s.index('    void startCourse()')
j=s.index('        course = std::move(next);',i)
s=s[:i]+'''    void restartCourse() {
        bestScene=stageIndex>=0?campaign.stages[stageIndex].path:file;
        bestTime=records[bestScene];
        playSource.validate();
        Course next(playSource);
        sim.emplace(playSource);
'''+s[j:]
i=s.index('        if (ui::IsKeyPressed(ImGuiKey_R')
j=s.index('        const float x =',i)
s=s[:i]+'''        if(pendingStage>=0){
            int index=std::exchange(pendingStage,-1);
            try{loadStage(index,menuOpen);}catch(const std::exception& e){menuError=e.what();}
        }
        if(!menuOpen && ui::IsKeyPressed(ImGuiKey_R,false)){restartCourse();cue(arcade::Retry);}
        auto& run=*course;
        if(!menuOpen && ui::IsKeyPressed(ImGuiKey_P,false) && !run.over()){paused=!paused;cue(arcade::Pause);}
        if(ui::IsKeyPressed(ImGuiKey_F1,false))stopCourse=true;
        if(!menuOpen && stageIndex>=0 && ui::IsKeyPressed(ImGuiKey_M,false)){
            menuOpen=true;pendingStage=stageIndex;cue(arcade::Select);
        }
        auto beforeState=run.state;
        auto beforeCount=run.collected;
'''+s[j:]
s=s.replace('        if (!paused && !run.over()) {','        if (!menuOpen && !paused && !run.over()) {').replace('clock.advance(check.course ?', 'clock.advance((check.course||check.campaign) ?')
s=s.replace('        if (check.course) {','''        if(!menuOpen){
            if(run.collected>beforeCount)cue(arcade::Core);
            if(beforeState!=run.state){
                if(run.state==Course::State::Running && stageIndex<0)cue(arcade::Start);
                if(run.state==Course::State::Crashed)cue(arcade::Crash);
                if(run.state==Course::State::Finished)
                    cue(stageIndex>=0 && stageIndex+1==int(campaign.stages.size())?arcade::Complete:arcade::Clear);
            }
        }
        if (check.course || check.campaign) {''')
s=s.replace('            bestTime = run.elapsed;', '            bestTime = records[bestScene] = run.elapsed;')
s=s.replace('        gameHud(run);','''        if(check.campaign && check.frame%10==0)
            std::ofstream(engineRoot/"campaign.log",std::ios::app)<<check.frame<<" "<<stageIndex<<" "<<menuOpen<<" "<<int(run.state)<<" "<<run.collected<<" "<<p[12]<<" "<<p[14]<<"\\n";
        if(menuOpen)mainMenu();
        else gameHud(run);''')
s=s.replace('        bool lost =','''        bool won=run.state==Course::State::Finished;
        bool hasNext=stageIndex>=0 && stageIndex+1<int(campaign.stages.size());
        bool lost =''')
s=s.replace('run.over() ? "COURSE CLEAR"', 'run.over() ? (stageIndex>=0&&!hasNext?"CAMPAIGN CLEAR":"COURSE CLEAR")')
s=s.replace(': project    ? project->name.c_str()',': stageIndex>=0 ? campaign.stages[stageIndex].name.c_str()\n                           : project    ? project->name.c_str()')
s=s.replace('        ui::BeginDisabled(run.over());','''        if(won && hasNext){
            if(primary("Next course   Enter")||ui::IsKeyPressed(ImGuiKey_Enter,false))pendingStage=stageIndex+1;
            check.mark("next course");
            ui::SameLine();
        }
        if(stageIndex>=0){
            if(ui::Button("Menu  M")){menuOpen=true;pendingStage=stageIndex;cue(arcade::Select);}
            ui::SameLine();
        }
        ui::BeginDisabled(run.over());''')
s=s.replace('            paused = !paused;', '            {paused = !paused;cue(arcade::Pause);}')
s=s.replace('            startCourse();','            {restartCourse();cue(arcade::Retry);}')
write('game.inl',s)
s=base('check.hpp').replace('    bool course=false;', '    bool course=false,campaign=false,author=false;')
s=s.replace('        if(course){','''        if(author){
            click(8,"tools");
            click(18,"campaign");
            click(28,"enable menu");
            click(40,"generate1");
            click(50,"generate2");
            click(60,"generate3");
            click(70,"campaign save");
            click(82,"preview menu");
            return;
        }
        if(campaign){
            using K=entry::Key;
            click(10,"next choice");
            click(25,"launch run");
            inputSetKeyState(K::KeyW,0,frame>40);
            return;
        }
        if(course){''')
write('check.hpp',s)

