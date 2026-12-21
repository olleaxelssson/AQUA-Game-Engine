from pathlib import Path
p=Path("Studio/main.cpp")
s=Path("build/before-tools/main.cpp").read_text()
s=s.replace('#include "check.hpp"','#include "check.hpp"\n#include "../Highland/scene.h"').replace('#include "workspace.inl"','#include "tools.inl"\n#include "workspace.inl"')
s=s.replace('        workspaceStyle();','''        workspaceStyle();
        originalStyle=ui::GetStyle();
        int pref=100;
        if(!automated && (std::ifstream(engineRoot/"Studio.scale")>>pref))
            scalePercent=std::clamp(pref,80,150);
        applyScale();''')
s=s.replace('        check.input(mouse);','''        if(appliedScale!=scalePercent){
            applyScale();
            persistScale();
        }
        check.input(mouse);''')
s=s.replace('        if (hub) {\n            window.m_dropFile','''        if(ui::GetIO().KeyCtrl && ui::IsKeyPressed(ImGuiKey_0,false))scalePercent=100;
        if(roadOpen){
            window.m_dropFile.clear();
            roadView();
            imguiEndFrame();
            bgfx::frame();
            return true;
        }
        if (hub) {
            window.m_dropFile''')
s=s.replace('            hubScreen();','            hubScreen();\n            scaleSettings();')
s=s.replace('        banner(w);','''        banner(w);
        auto bannerPos=ui::GetCursorScreenPos();
        ui::SetCursorScreenPos({margin+w-118*scaleFactor(),bannerPos.y-94});
        if(ui::Button("Settings"))settingsOpen=true;
        ui::SetCursorScreenPos(bannerPos);''')
s=s.replace('        project = next;', '        project = next;\n        roadLoaded=false;\n        inspectAsset.clear();\n        dependencies.clear();')
s=s.replace('        imguiDestroy();','        roadRenderer.destroy();\n        imguiDestroy();')
s=s.replace('        // An asset dragged','        scaleSettings();\n        physicsPanel();\n        assetPanel();\n        // An asset dragged')
s=s.replace('                            o.body = Body(body);','                            o.body = Body(body);\n                            if(o.body!=Body::Fixed)o.trigger=false;')
s=s.replace('                            ui::SliderFloat("##mass"','                            collisionFields(o);\n                            ui::SliderFloat("##mass"')
s=s.replace('                    bool pickTexture','                    if(maps(m)){ui::PopItemWidth();return;}\n                    bool pickTexture')
s=s.replace('                ui::MenuItem("Rename...")','                ui::MenuItem("Rename...")')
s=s.replace('                check.mark("delete");','''                check.mark("delete");
                if(ui::MenuItem("Inspect dependencies")){
                    assetsOpen=true;
                    inspectAsset=path;
                    dependencies.clear();
                    try{
                        for(auto& d:assetDependencies(path))dependencies.push_back(d.string());
                        if(dependencies.empty())dependencies.push_back("No direct references");
                    }catch(const std::exception& e){dependencies.push_back(e.what());}
                }''')
s=s.replace('84.f/(vp->WorkSize.y','84.f*scaleFactor()/(vp->WorkSize.y')
s=s.replace('docked | ImGuiWindowFlags_NoScrollbar','docked | ImGuiWindowFlags_HorizontalScrollbar')
s=s.replace('                sceneFilter[0]=0;\n        gpu->request(next, jobs);','                gpu->request(next, jobs);')
s=s.replace('        if (model.empty())\n            return;\n        Level next = level;', '        Level next = level;').replace('        o.model = model;', '        if(model.empty())o.name="Group";\n        o.model = model;')
s=s.replace('            if (ui::Button("Import model...",','            if(ui::GetContentRegionAvail().x>175*scaleFactor()){ui::SameLine();if(ui::Button("Group"))add("");}\n            if (ui::Button("Import model...",')
s=s.replace('        if (ui::Button("Home"))','        if(ui::Button("+ Group"))add("");\n        if (ui::Button("Home"))') if False else s
p.write_text(s)
p=Path("Studio/workspace.inl")
s=Path("build/before-tools/workspace.inl").read_text()
s=s.replace('    void togglePlay() {','    void togglePlay() {\n        hit.reset(); contacts.clear();')
s=s.replace('        addCommand("Reset layout"','''        addCommand("Editor settings","",[this]{settingsOpen=true;});
        addCommand("Physics debugger","",[this]{physicsOpen=true;});
        addCommand("Asset inspector","",[this]{assetsOpen=true;});
        if(!sim){
            addCommand("Highland driving","",[this]{enterRoad();});
            addCommand("Create group","",[this]{add("");});
        }
        addCommand("Reset layout"''')
s=s.replace('        if (ui::BeginViewportSideBar("##workspace", vp, ImGuiDir_Up, ui::GetFrameHeight() + 12, flags)) {','''        bool twoRows=vp->Size.x<940*scaleFactor();
        if (ui::BeginViewportSideBar("##workspace", vp, ImGuiDir_Up, ui::GetFrameHeight() + 12 + (twoRows?ui::GetFrameHeightWithSpacing():0), flags)) {''')
s=s.replace('vp->Size.x < 1000','vp->Size.x < 1190*scaleFactor()')
s=s.replace('                ui::SameLine(std::max(ui::GetItemRectMax().x + 12, vp->Size.x * .5f - (sim ? 92.f : 36.f)));','''                if(!twoRows)ui::SameLine(std::max(ui::GetItemRectMax().x + 12, vp->Size.x * .46f - (sim ? 92.f : 36.f)*scaleFactor()));
                else if(vp->Size.x>750*scaleFactor())ui::SameLine(0,20);''')
s=s.replace('                float buttons =','''                if(!twoRows)ui::SameLine(0,14);
                else if(vp->Size.x<=750*scaleFactor())ui::SameLine();
                toolMenu();
                float buttons =''')
s=s.replace('vp->Size.x > 1000','vp->Size.x > 1000*scaleFactor()').replace('400 : 100);','400 : 100)*scaleFactor();').replace('vp->Size.x - 85','vp->Size.x - 85*scaleFactor()')
s=s.replace('std::min(480.f,','std::min(480.f*scaleFactor(),')
p.write_text(s)
p=Path("Studio/tools.inl")
s=p.read_text(encoding="utf-8-sig").replace('roadRenderer.gpu.emplace(fs::path(entry::getExecutablePath()).parent_path()/"shaders");','''wchar_t exe[32768]{};
                GetModuleFileNameW(nullptr,exe,32768);
                roadRenderer.gpu.emplace(fs::path(exe).parent_path()/"shaders");''')
p.write_text(s)

