from pathlib import Path
p=Path("Studio/main.cpp")
s=p.read_text()
s=s.replace('        auto id = scenes[index].id;', '        sceneFilter[0]=0;\n        auto id = scenes[index].id;').replace('        recent = readRecent(recentFile);\n        forgetCaches();','        projectFilter[0]=0;\n        recent = readRecent(recentFile);\n        forgetCaches();').replace('        gpu->request(next, jobs);','        sceneFilter[0]=0;\n        gpu->request(next, jobs);')
s=s.replace('        ui::TextDisabled("%s", shown == "." ? "Project" : shown.c_str());\n        ui::SameLine();','''        if (ui::GetContentRegionAvail().x > ui::CalcTextSize(shown.c_str()).x+155) {
            ui::TextDisabled("%s", shown == "." ? "Project" : shown.c_str());
            ui::SameLine();
        }''').replace('"Search this folder and below", search','"Search assets...", search').replace('        check.mark("search");','        check.mark("search");\n        ui::SetItemTooltip("Search %s and subfolders",browseDir.string().c_str());')
s=s.replace('            draw->PushClipRect(a, {kindX - 8','''            bool showKind=b.x-a.x>275;
            if (!showKind) kindX=b.x;
            ui::SetItemTooltip("%s  /  %s",path.c_str(),kind);
            draw->PushClipRect(a, {kindX - 8''').replace('            draw->AddText({kindX','            if (showKind) draw->AddText({kindX')
s=s.replace('        if (!shown) ui::TextDisabled','        rowsShown=shown;\n        if (!shown) ui::TextDisabled').replace('    void hierarchy() {','    int rowsShown=0;\n    void hierarchy() {')
s=s.replace('        check.verify(int(level.objects.size()), tool','        check.workspace(immersive,rowsShown,tool,vw);\n        check.verify(int(level.objects.size()), tool')
s=s.replace('        ui::Separator();\n        if (!hubMessage.empty())','        ui::Dummy({w,1});\n        if (!hubMessage.empty())')
s=s.replace('            for (auto& r : recent) {','            int found=0;\n            for (auto& r : recent) {').replace('                ui::PushID(r.folder','                ++found;\n                ui::PushID(r.folder').replace('            if (removeThis)','            if (!found) ui::TextDisabled("No projects match your search.");\n            if (removeThis)')
s=s.replace('            ui::BeginChild','            ui::BeginChild')
s=s.replace('ImGuiDockNodeFlags_KeepAliveOnly);','ImGuiDockNodeFlags_KeepAliveOnly | ImGuiDockNodeFlags_PassthruCentralNode);')
p.write_text(s)
p=Path("Studio/check.hpp")
s=p.read_text().replace('entry::Key::KeyD, entry::Key::Delete','entry::Key::KeyK, entry::Key::Space, entry::Key::KeyD, entry::Key::Delete')
i=s.index('    }\n    void verify(')
s=s[:i]+'''        key(294, entry::Key::KeyK, ctrl);
        auto type = [&](int start, const std::string& value) {
            if (frame>=start && frame<start+int(value.size())) {
                const uint8_t ch[4] = {uint8_t(value[frame-start]),0,0,0};
                inputChar(1,ch);
            }
        };
        type(300,"rot");
        key(306,entry::Key::Return,0);
        click(314,"commands");
        click(323,"command:Maximize viewport");
        key(335,entry::Key::Space,ctrl);
        click(345,"find object");
        type(351,"PLINTH");
        click(362,"clear search");
    }
    void workspace(bool maximized,int rows,int tool,float width) {
        if (enabled && !hub && (frame==312 || frame==332 || frame==342 || frame==360 || frame==370))
            std::ofstream("workspace.log",std::ios::app) << frame << " " << maximized << " " << rows << " "
                << tool << " " << (width>1100) << "\\n";
'''+s[i:]
p.write_text(s)
p=Path('Scripts/TestStudio.ps1')
s=p.read_text(encoding="utf-8-sig").replace("Invoke-StudioCheck d3d11 '--ui-test'", """Invoke-StudioCheck d3d11 '--ui-test' d3d11 372
$workspace=(Get-Content "$root/workspace.log") -join ','
if ($workspace -ne '312 0 14 2 0,332 1 14 2 1,342 0 14 2 0,360 0 1 2 0,370 0 14 2 0'){throw "Unexpected workspace state $workspace"}""").replace('scene tabs, project hub','scene tabs, command palette, viewport restore, hierarchy search, project hub')
p.write_text(s)

