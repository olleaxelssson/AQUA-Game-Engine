from pathlib import Path
s=Path("build/ui-before/main.cpp").read_text(encoding="utf-8-sig")
def swap(a,b,v):
 global s
 i=s.index(a);s=s[:i]+v+s[s.index(b,i):]
swap('        auto& style = ui::GetStyle();','        timer.reset();','        workspaceStyle();\n')
swap('        ui::PushStyleColor(ImGuiCol_TableHeaderBg','            ui::OpenPopup("New project");','''        float margin = std::clamp(io.DisplaySize.x*.065f,16.f,100.f);
        float w = io.DisplaySize.x-2*margin;
        ui::SetCursorPos({margin,margin*.64f});
        ui::BeginGroup();
        banner(w);
        if (primary("+  New project",{146,32}))
''')
s=s.replace('ui::Button("Add existing...")','ui::Button("Add existing...",{138,32})').replace('"Continue without a project"))','"Continue without a project",{0,32}))')
s=s.replace('        ui::Spacing();\n        if (!hubMessage.empty())','''        ui::SetCursorPosX(margin);
        ui::Dummy({0,36});
        ui::AlignTextToFramePadding();
        ui::Text("Recent projects    %zu",recent.size());
        if (!recent.empty()) {
            ui::SameLine(margin+w-256);
            ui::SetNextItemWidth(256);
            ui::InputTextWithHint("##recent","Search name or folder",projectFilter,sizeof(projectFilter));
        }
        ui::Separator();
        if (!hubMessage.empty())''',1)
s=s.replace('ui::TextDisabled("No projects yet. Create one, or add an existing project folder.");','''{
                ui::Dummy({0,20});
                ui::TextUnformatted("Your library is empty");
                ui::TextDisabled("Create a sample scene with New project or choose an existing project.engine file.");
            }''').replace('io.DisplaySize.x - 96','w').replace('                ui::PushID(r.folder','''                if (!matches(r.name,projectFilter) && !matches(r.folder.string(),projectFilter)) continue;
                ui::PushID(r.folder''').replace('        ui::PopStyleColor(4);\n        ui::End();\n    }\n    void markSaved','        ui::End();\n    }\n    void markSaved')
s=s.replace('if (io.WantTextInput || dragging)','if (io.WantTextInput || dragging || ui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopup))').replace('        if (ctrl && ui::IsKeyPressed(ImGuiKey_S,','''        if (ctrl && ui::IsKeyPressed(ImGuiKey_K,false))
            requestCommands = true;
        else if (ctrl && ui::IsKeyPressed(ImGuiKey_Space,false))
            immersive = !immersive;
        else if (ctrl && ui::IsKeyPressed(ImGuiKey_S,''')
s=s.replace('        if (resetLayout ||','''        if (immersive) {
            ui::DockSpaceOverViewport(id,vp,ImGuiDockNodeFlags_KeepAliveOnly);
            vx=vp->WorkPos.x; vy=vp->WorkPos.y;
            vw=vp->WorkSize.x; vh=vp->WorkSize.y;
            return;
        }
        if (resetLayout ||''').replace('ImGuiDir_Down, .3f','ImGuiDir_Down, .35f').replace('ImGuiDir_Up, .19f','ImGuiDir_Up, std::clamp(84.f/(vp->WorkSize.y*.65f),.1f,.33f)')
swap('    void hierarchy()','            if (ui::Button("+ Box"))','''#include "workspace.inl"
    void hierarchy() {
        ui::TextColored(rgb(0x75ecda),"HIERARCHY");
        ui::SameLine();
        ui::TextDisabled("%zu",level.objects.size());
        if (!sim) {
''')
swap('            if (ui::Button("Import model..."))','            ui::PushID(i);', '''            if (ui::Button("Import model...",{-1,0})) importDialog();
        }
        ui::SetNextItemWidth(*sceneFilter ? -34.f : -1.f);
        ui::InputTextWithHint("##objects","Find object...",sceneFilter,sizeof(sceneFilter));
        check.mark("find object");
        if (*sceneFilter) {
            ui::SameLine();
            if (ui::Button("X##clear")) sceneFilter[0]=0;
            check.mark("clear search");
        }
        float room=ui::GetContentRegionAvail().y-3*ui::GetFrameHeightWithSpacing()-10;
        ui::BeginChild("Objects", {0,std::max(80.f,room)}, ImGuiChildFlags_Borders);
        int shown=0;
        for (int i = 0; i < int(level.objects.size()); i++) {
            auto& o = level.objects[i];
            if (!matches(o.name,sceneFilter)) continue;
            ++shown;
''')
s=s.replace('                select(i, ui::GetIO().KeyCtrl, ui::GetIO().KeyShift);','''                select(i, ui::GetIO().KeyCtrl, ui::GetIO().KeyShift && !*sceneFilter);
            if (ui::IsItemHovered() && ui::IsMouseDoubleClicked(0)) focus();
            ui::SetItemTooltip("%s   /   Double-click to focus",o.name.c_str());''',1)
swap('        ui::EndChild();\n        if (!sim && !level.objects.empty())','        if (!level.objects.empty()) {','''        if (!shown) ui::TextDisabled(*sceneFilter?"No matches":"Empty scene");
        ui::EndChild();
        ui::TextDisabled("%d shown    %zu selected",shown,selection.size());
        if (!sim && !level.objects.empty()) {
            if (ui::Button("Clone")) duplicate();
            check.mark("Clone");
            ui::SameLine();
            if (ui::Button("Delete")) remove();
        }
        if (ui::Button("Home")) homeView();
        ui::SetItemTooltip("Right drag to orbit, middle drag to pan, scroll to zoom");
''')
s=s.replace('        ui::TextWrapped("%s", message.c_str());\n    }\n    void inspector','    }\n    void inspector')
s=s.replace('        layout();','        workspaceBars();\n        layout();\n        if (!immersive) {')
swap('        sceneTabs();\n        ui::TextColored','        ui::End();\n        ui::Begin("Content"','        sceneTabs();\n        toolsRow();\n')
s=s.replace('        console();\n','        console();\n        }\n')
s=s.replace('            hubTest |= arg == "--hub";','''            hubTest |= arg == "--hub";
            if (automated && arg == "--compact")
                entry::setWindowSize(entry::kDefaultWindowHandle,960,600);''')
Path('Studio/main.cpp').write_text(s,encoding='utf-8')
