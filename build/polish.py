from pathlib import Path
p=Path("Studio/main.cpp")
s=p.read_text()
s=s.replace('        sceneFilter[0]=0;\n        auto id','        auto id').replace('        level = std::move(scene.level);','        sceneFilter[0]=0;\n        level = std::move(scene.level);')
a=s.index('        if (ui::SmallButton(showConsole')
b=s.index('        ui::Separator();',a)
s=s[:a]+'''        if (showConsole ? primary("Log") : ui::Button("Log")) showConsole=!showConsole;
        ui::SameLine();
        if (showProfiler ? primary("Profiler") : ui::Button("Profiler")) showProfiler=!showProfiler;
        if (showConsole) {
            ui::SameLine();
            if (issuesOnly ? primary("Issues") : ui::Button("Issues")) issuesOnly=!issuesOnly;
            ui::SetItemTooltip("Only warnings and errors");
        }
'''+s[b:]
s=s.replace('    void console() {','    bool issuesOnly=false;\n    void console() {').replace('            for (auto& entry : logHistory()) {','''            bool any=false;
            ui::PushTextWrapPos(0);
            for (auto& entry : logHistory()) {
                if (issuesOnly && entry.severity < Severity::Warning) continue;
                any=true;''').replace('            if (ui::GetScrollY() >= ui::GetScrollMaxY())','''            ui::PopTextWrapPos();
            if (!any) ui::TextDisabled(issuesOnly?"No warnings or errors":"No messages");
            if (ui::GetScrollY() >= ui::GetScrollMaxY())''')
s=s.replace('    void inspector() {','''    void vectorFields(const char* label, float& x, float& y, float& z, float speed, bool scale=false) {
        ui::TextUnformatted(label);
        ui::PushID(label);
        float* fields[]={&x,&y,&z};
        const char* names[]={"X","Y","Z"};
        unsigned colors[]={0xff9090,0x82ddb1,0x87beff};
        float width=std::floor((ui::GetContentRegionAvail().x-2*ui::GetStyle().ItemSpacing.x)/3);
        for (int i=0;i<3;i++) {
            if (i) ui::SameLine();
            ui::PushID(i);
            ui::SetNextItemWidth(width);
            ui::DragFloat("##value",fields[i],speed,scale?.05f:0.f,scale?100.f:0.f,
                          scale?"%.2f":"%.3f",scale?ImGuiSliderFlags_AlwaysClamp:0);
            changed();
            auto a=ui::GetItemRectMin();
            auto b=ui::GetItemRectMax();
            ui::GetWindowDrawList()->AddLine({a.x+2,a.y+3},{a.x+2,b.y-3},ui::GetColorU32(rgb(colors[i])),2);
            ui::SetItemTooltip("%s  /  %s",label,names[i]);
            ui::PopID();
        }
        ui::PopID();
    }
    void inspector() {''')
a=s.index('                ui::Text("Position");\n                ui::DragFloat3("##pos"')
b=s.index('                if (o.model == "@sphere")',a)
s=s[:a]+'''                vectorFields("Position",t.position.x,t.position.y,t.position.z,.025f);
                vectorFields("Rotation (rad)",t.rotation.x,t.rotation.y,t.rotation.z,.015f);
'''+s[b:]
s=s.replace('                    if (ui::DragFloat("##scale",','                    ui::TextUnformatted("Scale");\n                    if (ui::DragFloat("##scale",',1)
a=s.index('                } else\n                    ui::DragFloat3("##scale"')
b=s.index('                if (ui::CollapsingHeader("Material"',a)
s=s[:a]+'''                    changed();
                } else
                    vectorFields("Scale",t.scale.x,t.scale.y,t.scale.z,.02f,true);
'''+s[b:]
s=s.replace('if (ui::IsItemHovered() && ui::IsMouseDoubleClicked(0)) focus();','if (ui::IsItemHovered() && ui::IsMouseDoubleClicked(0)) {select(i); focus();}')
p.write_text(s)
p=Path('Studio/workspace.inl')
s=p.read_text(encoding="utf-8-sig").replace('vp->Size.x < 900','vp->Size.x < 1000').replace('vp->Size.x>900','vp->Size.x>1000')
s=s.replace('ui::SameLine(std::max(ui::GetItemRectMax().x+10, vp->Size.x-(compact ? 166.f : 277.f)));','''float buttons = ui::CalcTextSize(compact ? "Find" : "Commands   Ctrl+K").x +
                    ui::CalcTextSize(immersive ? "Restore" : "Maximize").x + 4*ui::GetStyle().FramePadding.x +
                    ui::GetStyle().ItemSpacing.x + 10;
                ui::SameLine(std::max(ui::GetItemRectMax().x+10, vp->Size.x-buttons));''')
s=s.replace('if (ui::Button("Step")) { paused=true; sim->step(float(clock.step)); }','if (ui::Button("Step")) pending=[this]{ paused=true; sim->step(float(clock.step)); };')
s=s.replace('if (ui::IsWindowAppearing())','if (ui::IsWindowAppearing())',1)
p.write_text(s)

