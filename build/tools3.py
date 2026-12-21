from pathlib import Path
p=Path("Studio/tools.inl")
s=p.read_text().replace('        highland::compose(roadRenderer,roadScene,roadStream);','''        // Studio uses the same view IDs for shadow maps and post-process targets.
        // Highland submits every layer directly to the swap chain.
        for(uint16_t i=0;i<uint16_t(engine::Layer::Count);++i)
            bgfx::setViewFrameBuffer(i,BGFX_INVALID_HANDLE);
        highland::compose(roadRenderer,roadScene,roadStream);''')
s=s.replace('    bool settingsOpen=', '    bool worldAxes=false;\n    bool settingsOpen=')
s=s.replace('            ui::TextDisabled("Renderer on next launch");','''            bool vsync=(resetFlags & BGFX_RESET_VSYNC)!=0;
            if(ui::Checkbox("VSync",&vsync)){
                resetFlags^=BGFX_RESET_VSYNC;
                bgfx::reset(width,height,resetFlags);
            }
            ui::TextDisabled("Renderer on next launch");''')
s=s.replace('435*scaleFactor()', '466*scaleFactor()')
s=s.replace('ui::SetNextWindowPos(vp->GetCenter(),ImGuiCond_Appearing','ui::SetNextWindowPos(vp->GetCenter(),ImGuiCond_Always')
s=s.replace('            if(ui::MenuItem("Reset layout"))','''            if(ui::MenuItem("Content grid",nullptr,thumbnails))thumbnails=!thumbnails;
            if(ui::MenuItem("World axes",nullptr,worldAxes))worldAxes=!worldAxes;
            if(ui::MenuItem("Reset layout"))''')
p.write_text(s)
p=Path("Studio/main.cpp")
s=p.read_text().replace('        applyScale();\n    }\n    void history','''        if(automated)for(int i=1;i<argc;++i){
            auto arg=std::string(argv[i]);
            if(arg=="--road-preview")enterRoad();
            if(arg=="--large-ui") scalePercent=150;
            if(arg=="--grid")thumbnails=true;
        }
        applyScale();
    }
    void history''')
s=s.replace('operation, ImGuizmo::LOCAL, local.m','operation, worldAxes && tool!=3 ? ImGuizmo::WORLD : ImGuizmo::LOCAL, local.m')
s=s.replace('        if (ui::GetContentRegionAvail().x > ui::CalcTextSize(shown','        if (ui::GetContentRegionAvail().x > ui::CalcTextSize(shown')
s=s.replace('            ui::Begin("Toolbar", nullptr, docked | ImGuiWindowFlags_HorizontalScrollbar);','''            ui::PushStyleVar(ImGuiStyleVar_WindowPadding,{6,3});
            ui::PushStyleVar(ImGuiStyleVar_FramePadding,{5,2});
            ui::PushStyleVar(ImGuiStyleVar_ItemSpacing,{5,3});
            ui::Begin("Toolbar", nullptr, docked | ImGuiWindowFlags_HorizontalScrollbar);''')
s=s.replace('            toolsRow();\n            ui::End();','            toolsRow();\n            ui::End();\n            ui::PopStyleVar(3);')
s=s.replace('        if (ui::Button("Import model...", {-1, 0}))','        if (ui::Button("Import model...", {-1, 0}))')
s=s.replace('                ui::SameLine();\n                ui::Checkbox("Cast shadow"','                if(ui::GetContentRegionAvail().x>193*scaleFactor())ui::SameLine();\n                ui::Checkbox("Cast shadow"')
s=s.replace('        if (ui::Button("Clone"))','        if (ui::Button("Clone"))')
s=s.replace('    void scaleSettings()', '    void scaleSettings()')
s=s.replace('        if(roadOpen){','        if(roadOpen){')
s=s.replace('        if(check.enabled && check.frame==530)','        if(check.enabled && check.frame==530)')
s=s.replace('        ui::SetNextItemWidth(std::max(80.f, ui::GetContentRegionAvail().x));','        ui::SetNextItemWidth(-1);')
s=s.replace('        if (ui::Button("Add existing...", {138, 32}))','        if (ui::Button("Add existing...", {138*scaleFactor(), 32*scaleFactor()}))')
s=s.replace('primary("+  New project", {146, 32})','primary("+  New project", {146*scaleFactor(), 32*scaleFactor()})').replace('"Continue without a project", {0, 32}','"Continue without a project", {0, 32*scaleFactor()}')
s=s.replace('            ui::SameLine(); // Without a project','            if(w>550*scaleFactor())ui::SameLine(); // Without a project')
s=s.replace('            ui::SameLine(margin + w - 256);','            if(w>480*scaleFactor())ui::SameLine(margin + w - 256);')
p.write_text(s)
p=Path('Studio/workspace.inl')
s=p.read_text()
a=s.index('        ui::SameLine();\n        if (ui::GetContentRegionAvail().x > 110')
b=s.index('\n    }',a)
s=s[:a]+'''        ui::SameLine();
        if(ui::GetContentRegionAvail().x>78*scaleFactor()){
            if(ui::Button(worldAxes?"World":"Local"))worldAxes=!worldAxes;
            ui::SetItemTooltip("Move and rotate in local or world space. Scale uses local axes.");
            ui::SameLine();
        }
        if(ui::GetContentRegionAvail().x>70*scaleFactor()){
            if(ui::Button("View"))ui::OpenPopup("Camera views");
            if(ui::BeginPopup("Camera views")){
                if(ui::MenuItem("Perspective"))homeView();
                if(ui::MenuItem("From above")){angle=0;elevation=1.54f;}
                if(ui::MenuItem("From front")){angle=0;elevation=0;}
                if(ui::MenuItem("From right")){angle=1.570796f;elevation=0;}
                if(ui::MenuItem("Frame selection","F"))focus();
                if(ui::MenuItem("Reset layout"))resetLayout=true;
                ui::EndPopup();
            }
        }'''+s[b:]
s=s.replace('const float h = 156;', 'const float h = 156*scaleFactor();').replace('p.y + 49','p.y + 49*scaleFactor()').replace('p.y + 102','p.y + 102*scaleFactor()')
p.write_text(s)

