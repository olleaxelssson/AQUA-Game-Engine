from pathlib import Path
def base(f):return Path('build/pre-arcade/'+f).read_text(encoding="utf-8-sig")
def write(f,s):Path("Studio/"+f).write_text(s)
s=base('campaign.hpp').replace('namespace arcade {','#include "music.hpp"\nnamespace arcade {',1)
s=s.replace('    std::string name, path;', '    std::string name, path;\n    int track=0;')
s=s.replace('    bool menu = false;', '''    bool menu = false;
    bool musicEnabled=false;
    float musicVolume=.38f;
    std::array<Score,4> scores{preset(0),preset(1),preset(2),preset(3)};''')
s=s.replace('tag != "FLUX1"','(tag != "FLUX1" && tag!="FLUX2")')
s=s.replace('        for (auto& stage : stages) {\n            if (!(in', '        int defaultTrack=0;\n        for (auto& stage : stages) {\n            stage.track=defaultTrack++%4;\n            if (!(in')
s=s.replace('            validatePath(stage.path);','''            if(tag=="FLUX2" && (!(in>>stage.track) || stage.track< -1 || stage.track>=4))
                throw std::runtime_error("Invalid stage track");
            validatePath(stage.path);''',1)
s=s.replace('    }\n    void save() const {','''        if(tag=="FLUX2"){
            if(!(in>>musicEnabled>>musicVolume) || !(musicVolume>=0&&musicVolume<=1))throw std::runtime_error("Invalid soundtrack");
            for(auto& score:scores)readScore(in,score);
        }
    }
    void save() const {''')
s=s.replace('out << "FLUX1 "', 'out << "FLUX2 "').replace('std::quoted(stage.path) << "\\n";','std::quoted(stage.path) << " " << stage.track << "\\n";')
s=s.replace('        out.close();','        out<<musicEnabled<<" "<<musicVolume<<"\\n";\n        for(auto& score:scores)writeScore(out,score);\n        out.close();',1)
a=s.index('        std::ofstream out(output /')
b=s.index('    }\n    return output;',a)
wave='inline void writeWave(const fs::path& path,const std::vector<short>& data){\n        std::ofstream out(path,std::ios::binary);\n'+s[s.index('        out.exceptions',a):b]+'}\n'
s=s[:a]+'        writeWave(output/(std::string(names[n])+".wav"),data);\n'+s[b:]
s=s.replace('inline fs::path exportAudio',wave+'inline fs::path exportAudio')
s=s.replace('bool play(std::vector<short> data)', 'bool play(std::vector<short> data,bool loop=false)').replace('        header.lpData =', '        if(loop){header.dwFlags=WHDR_BEGINLOOP|WHDR_ENDLOOP;header.dwLoops=0xffffffffu;}\n        header.lpData =')
write('campaign.hpp',s)
s=base('campaign.inl').replace('        campaign = {};','        silence();\n        campaign = {};').replace('stem().string(), relative});','stem().string(), relative,int(campaign.stages.size()%4)});')
s=s.replace('                ui::EndTabBar();','''                bool motionTab=ui::BeginTabItem("Course");
                check.mark("course page");
                if(motionTab){coursePage(action);ui::EndTabItem();}
                else motionPreview=motionPlaying=false;
                bool musicTab=ui::BeginTabItem("Music");
                check.mark("music page");
                if(musicTab){musicPage();ui::EndTabItem();}
                else if(audition)silence();
                ui::EndTabBar();''')
s=s.replace('        stageIndex = -1;','        silence();\n        stageIndex = -1;')
write('campaign.inl',s)
s=base("workspace.inl").replace('            if(course){','            silence();\n            if(course){')
write('workspace.inl',s)
s=base('main.cpp').replace('#include "campaign.inl"','#include "director.inl"\n#include "campaign.inl"').replace('        campaignEditor();','''        if(!campaignOpen || sim){
            motionPreview=motionPlaying=false;
            if(audition)silence();
        }
        campaignEditor();''')
s=s.replace('        if (!gizmo(poses))','''        if(motionPreview && !sim){
            std::vector<float> offset(poses.size());
            for(size_t i=0;i<poses.size();i++){
                auto& obj=level.objects[i];
                if(obj.role==GameRole::Sweeper)offset[i]=sweepPosition(obj,previewTime).x-obj.transform.position.x;
                else if(obj.parent>=0)offset[i]=offset[obj.parent];
                poses[i].m[12]+=offset[i];
            }
            pick(poses);
        }else if (!gizmo(poses))''')
s=s.replace('            check.author |=','            check.director |= check.enabled && arg=="--director-check";\n            check.author |=')
write('main.cpp',s)
s=base('check.hpp').replace('    bool course = false','    bool director=false;\n    bool course = false')
s=s.replace('        if (author) {','''        if(director){
            click(8,"tools");click(18,"campaign");click(28,"course page");
            for(int i=0;i<4;i++){
                int t=40+i*36;
                const auto key="edit"+std::to_string(i);
                click(t,key.c_str());click(t+12,"populate");click(t+24,"save active");
            }
            click(198,"music page");click(210,"enable music");click(223,"audition");click(235,"export loop");
            click(247,"campaign save");
            return;
        }
        if (author) {''')
write('check.hpp',s)
s=base('game.inl').replace(r'Hazard\0Finish\0',r'Hazard\0Finish\0Sweeper\0Shield\0Boost\0Checkpoint\0').replace('        if (o.role == GameRole::Player) {','        courseFields(o);\n        if (o.role == GameRole::Player) {',1)
s=s.replace('        if (!menuOpen && ui::IsKeyPressed(ImGuiKey_R, false)) {','''        if(!menuOpen && ui::IsKeyPressed(ImGuiKey_C,false))continueCourse();
        if (!menuOpen && ui::IsKeyPressed(ImGuiKey_R, false)) {''')
s=s.replace('    void courseFrame() {','''    void continueCourse(){
        if(!course->resume())return;
        sim.emplace(course->display);
        paused=false;clock={};cue(arcade::Retry);
    }
    void courseFrame() {''')
s=s.replace('        auto beforeState = run.state;', '        syncMusic();\n        unsigned beforeEvents=run.events;\n        auto beforeState = run.state;')
a=s.index('                              run.drive(');b=s.index('                          });',a)
s=s[:a]+'''                              run.step(*sim,x,z,float(clock.step));
'''+s[b:]
s=s.replace('        run.check(p[13]);','        if(run.events!=beforeEvents)cue(arcade::Select);')
s=s.replace('            if (o.role == GameRole::Pickup) {','            if (o.role == GameRole::Pickup || o.role==GameRole::Shield) {')
s=s.replace('        Camera chase;', '''        auto& paint=run.display.objects[run.player].material;
        paint.emissive=run.shieldLeft>0?Color{.04f,.6f,3.f}:run.boostLeft>0?Color{.08f,2,.34f}:playSource.objects[run.player].material.emissive;
        Camera chase;''')
s=s.replace('        if (ready || paused || run.over()) {','''        bool canContinue=lost && run.checkpoint.index!=SIZE_MAX;
        if(!ready && !paused && !run.over()){
            int r=0;
            auto badge=[&](std::string text,ImU32 colour){
                float top=(103+39*r++)*s;
                panel(22*s,top,216,34);label(36*s,top+7*s,17,colour,text);
            };
            if(run.checkpoint.index!=SIZE_MAX)badge("CHECKPOINT  /  SAVED",mint);
            if(run.shieldLeft>0)badge(std::format("SHIELD   {:.1f} s",run.shieldLeft),IM_COL32(105,176,255,255));
            if(run.boostLeft>0)badge(std::format("BOOST   {:.1f} s",run.boostLeft),IM_COL32(98,255,153,255));
            if(run.noticeLeft>0)label(w*.5f,122*s,21,mint,run.notice,true);
        }
        if (ready || paused || run.over()) {''')
s=s.replace('run.over() ? "R   /   Retry"', 'canContinue ? "C   /   Continue       R   /   Full retry" : run.over() ? "R   /   Retry"')
s=s.replace('        if (won && hasNext) {','''        if(canContinue){
            if(primary(std::format("Continue  C   +{:.1f}s",run.display.objects[run.checkpoint.index].penalty).c_str()))continueCourse();
            ui::SameLine();
        }
        if (won && hasNext) {''')
write('game.inl',s)

