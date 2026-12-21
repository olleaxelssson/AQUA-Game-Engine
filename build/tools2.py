from pathlib import Path
p=Path('Studio/check.hpp')
s=p.read_text().replace('        click(362, "clear search");','''        click(362, "clear search");
        click(375,"settings");
        click(385,"scale150");
        click(405,"scale125");
        click(416,"settings done");
        click(428,"tools");
        click(438,"drive");
        click(456,"road save");
        click(466,"road back");
        click(480,"Play");
        click(490,"tools");
        click(500,"physics debugger");
        click(511,"ray");
        click(523,"Play");''')
p.write_text(s)
p=Path('Scripts/TestStudio.ps1')
s=p.read_text().replace("d3d11 372","""d3d11 532
if((Get-Content "$root/Studio.scale") -ne '125'){throw 'UI scale was not saved'}
if(!(Select-String '^HIGHLAND2 ' "$root/Highland.scene" -Quiet)){throw 'Highland save failed'}
if((Get-Content "$root/tools.log") -ne '125 1 1 0 14'){throw 'Settings, physics debugger or scene restore failed'}""")
p.write_text(s)
p=Path('Studio/main.cpp')
s=p.read_text().replace('        check.workspace(immersive','''        if(check.enabled && check.frame==530)
            std::ofstream(engineRoot/"tools.log")<<appliedScale<<" "<<physicsOpen<<" "<<roadLoaded<<" "<<bool(sim)<<" "<<level.objects.size()<<"\\n";
        check.workspace(immersive''')
s=s.replace('                    if (o.parent < 0) {','                    if (o.parent < 0 && !o.model.empty()) {')
s=s.replace('    void content() {','    bool thumbnails=false;\n    void content() {')
s=s.replace('        if (ui::GetContentRegionAvail().x > ui::CalcTextSize(shown','''        if(ui::SmallButton(thumbnails?"List":"Grid"))thumbnails=!thumbnails;
        ui::SameLine();
        if (ui::GetContentRegionAvail().x > ui::CalcTextSize(shown''')
s=s.replace('        constexpr float icon = 32;','''        float icon=(thumbnails?64.f:32.f)*scaleFactor();
        float cell=112*scaleFactor();
        int column=0,columns=std::max(1,int(ui::GetContentRegionAvail().x/cell));''')
s=s.replace('            ui::Selectable("##item", false, ImGuiSelectableFlags_AllowDoubleClick, {0, icon});','''            if(thumbnails && column++%columns) ui::SameLine();
            ImVec2 size=thumbnails?ImVec2{cell-ui::GetStyle().ItemSpacing.x,icon+ui::GetTextLineHeight()+10}:ImVec2{0,icon};
            ui::Selectable("##item", false, ImGuiSelectableFlags_AllowDoubleClick,size);''')
s=s.replace('            if (bgfx::isValid(texture))\n                // Render targets','''            auto origin=thumbnails?ImVec2{(a.x+b.x-icon)*.5f,a.y+3}:a;
            if(thumbnails)draw->AddRectFilled(origin,{origin.x+icon,origin.y+icon},IM_COL32(13,17,26,160),4);
            if (bgfx::isValid(texture))
                // Render targets''').replace('0), a, {a.x + icon, a.y + icon},','0), origin, {origin.x + icon, origin.y + icon},')
s=s.replace('            bool showKind=b.x-a.x>275;','''            if(thumbnails)textY=origin.y+icon+2;
            bool showKind=!thumbnails && b.x-a.x>275*scaleFactor();''').replace('draw->AddText({a.x + icon + 8, textY}', 'draw->AddText({thumbnails?a.x+4:a.x + icon + 8, textY}')
s=s.replace('    void init(int argc','    int preferredApi=0;\n    void init(int argc')
s=s.replace('        logToFile("Studio.log");','''        int api=0;
        if(std::ifstream(engineRoot/"Studio.renderer")>>api) preferredApi=std::clamp(api,0,2);
        if(argc==1)args.m_type=preferredApi==1?bgfx::RendererType::Vulkan:preferredApi==2?bgfx::RendererType::OpenGL:bgfx::RendererType::Direct3D11;
        logToFile("Studio.log");''')
p.write_text(s)
p=Path('Studio.cmd')
p.write_text(p.read_text().replace('Studio.exe --d3d11','Studio.exe'))
p=Path('Studio/tools.inl')
s=p.read_text().replace('368*scaleFactor()','435*scaleFactor()').replace('            if(ui::Button("Reset layout"))','''            ui::TextDisabled("Renderer on next launch");
            ui::SetNextItemWidth(-1);
            if(ui::Combo("##backend",&preferredApi,"Direct3D 11\\0Vulkan\\0OpenGL\\0") && !automated)
                std::ofstream(engineRoot/"Studio.renderer")<<preferredApi;
            if(ui::Button("Reset layout"))''')
s=s.replace('        changed();\n        ui::SliderFloat("##normalStrength"', '''        m.emissive.r=std::clamp(m.emissive.r,0.f,1000.f);
        m.emissive.g=std::clamp(m.emissive.g,0.f,1000.f);
        m.emissive.b=std::clamp(m.emissive.b,0.f,1000.f);
        changed();
        ui::SliderFloat("##normalStrength"''')
p.write_text(s)

