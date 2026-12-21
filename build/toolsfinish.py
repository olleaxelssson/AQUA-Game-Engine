from pathlib import Path
import subprocess
exe="build/ui-format/clang_format/data/bin/clang-format.exe"
def fmt(text):
 return subprocess.check_output([exe,'-style={BasedOnStyle: LLVM, IndentWidth: 4, ColumnLimit: 118, SortIncludes: Never, PointerAlignment: Left, AllowShortFunctionsOnASingleLine: InlineOnly}'],input=text.encode()).decode().replace('\r\n','\n')
p=Path("Studio/main.cpp")
s=p.read_text(encoding="utf-8-sig").replace('if(!automated && (std::ifstream(engineRoot/"Studio.scale")>>pref))','if((!automated || (check.enabled && check.hub)) && (std::ifstream(engineRoot/"Studio.scale")>>pref))')
s=s.replace('            hubScreen();','''            if(check.enabled && check.frame==4)
                std::ofstream(engineRoot/"scale.log")<<appliedScale<<"\\n";
            hubScreen();''')
s=s.replace('        if (ui::Button("Import model...", {-1, 0}))','        if (ui::Button("Import model...", {-1, 0}))')
s=s.replace('            if(ui::GetContentRegionAvail().x>175*scaleFactor())','            if(ui::GetContentRegionAvail().x>175*scaleFactor())')
s=s.replace('        if (!sim) {\n            if (ui::Button("+ Box"))','        if (!sim) {\n            if (ui::Button("+ Box"))')
s=s.replace('        if (ui::Button("Home"))','        if (ui::Button("Home"))')
s=s.replace('        if (ui::Button("Import model...", {-1, 0}))','        if (ui::Button("Import model...", {-1, 0}))')
s=s.replace('            sceneTabs();','            sceneTabs();')
s=s.replace('            ui::Begin("Toolbar", nullptr, docked | ImGuiWindowFlags_HorizontalScrollbar);','            ui::Begin("Toolbar", nullptr, docked | ImGuiWindowFlags_HorizontalScrollbar);')
s=s.replace('        if (ui::Button("New project"))','        if (ui::Button("New project"))')
s=s.replace('        if (ui::Button("Home"))','        if (ui::Button("Home"))')
s=s.replace('        if(roadOpen){','        if(roadOpen){')
s=s.replace('        if (ui::Button("Add existing...",','        if (ui::Button("Add existing...",')
s=s.replace('        if (ui::Button("Add existing...",','        if (ui::Button("Add existing...",')
s=s.replace('        if (ui::Button("Home"))','        if (ui::Button("Home"))')
s=s.replace('        if (ui::Button("Home"))','        if (ui::Button("Home"))')
s=s.replace('        if (ui::Button("Home"))','        if (ui::Button("Home"))')
for start,end in [('    int preferredApi','    void history('),('    std::set<int> folded','    void vectorFields'),('    bool thumbnails=', '    void add(std::string')]:
 i=s.index(start);j=s.index(end,i)
 s=s[:i]+fmt("struct Editor {\n"+s[i:j]+"\n};\n").split('{\n',1)[1].rsplit('};',1)[0]+s[j:]
p.write_text(s)
for file in ['tools','workspace']:
 p=Path('Studio/'+file+'.inl')
 s=p.read_text(encoding="utf-8-sig").replace('*relative.begin()==".."','relative.generic_string().find("..")!=std::string::npos').replace('!dirty() && fs::is_regular_file(file)','!dirty() && !file.empty()')
 s=s.replace('auto relative=fs::relative(file,project->folder);','if(!fs::is_regular_file(file))throw std::runtime_error("Save the level before setting it as the startup scene.");\n                            auto relative=fs::relative(file,project->folder);')
 s=s.replace('ui::SetNextWindowPos(vp->GetCenter(),ImGuiCond_Always','ui::SetNextWindowPos(vp->GetCenter(),ImGuiCond_Always')
 p.write_text(fmt("struct Editor {\n"+s+"\n};\n").split('{\n',1)[1].rsplit('};',1)[0])
p=Path("Scripts/TestStudio.ps1")
s=p.read_text().replace('$game="$root/Projects/Test Game"','''if((Get-Content "$root/scale.log") -ne '125'){throw 'UI scale did not survive relaunch'}
$game="$root/Projects/Test Game"''')
p.write_text(s)

