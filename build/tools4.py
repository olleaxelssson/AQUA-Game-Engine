from pathlib import Path
p=Path("Studio/main.cpp")
s=p.read_text(encoding="utf-8-sig")
s=s.replace('    int rowsShown = 0;','''    std::set<int> folded;
    int rowsShown = 0;''')
for start in ['    void restore(Scene scene, bool load = true) {','    void replace(Level next, int index) {']:
 s=s.replace(start,start+'\n        folded.clear();')
s=s.replace('        gpu->request(a.back(), jobs);','        folded.clear();\n        gpu->request(a.back(), jobs);')
i=s.index('        int shown = 0;',s.index('    void hierarchy()'))
j=s.index('        rowsShown = shown;',i)
s=s[:i]+'''        // A parent always precedes its children in a validated Level. Display depth-first
        // without changing any indices used by physics, prefabs or the Inspector.
        const int root=int(level.objects.size());
        std::vector<std::vector<int>> children(root+1);
        for(int i=0;i<root;++i){
            int p=level.objects[i].parent;
            children[p<0?root:p].push_back(i);
        }
        std::vector<std::pair<int,int>> stack{{root,-1}};
        std::vector<std::pair<int,int>> rows;
        while(!stack.empty()){
            auto [i,depth]=stack.back();
            stack.pop_back();
            if(i!=root && matches(level.objects[i].name,sceneFilter))rows.emplace_back(i,depth);
            if(!*sceneFilter && folded.contains(i))continue;
            for(auto it=children[i].rbegin();it!=children[i].rend();++it)stack.emplace_back(*it,depth+1);
        }
        int shown=int(rows.size());
        int anchor=-1;
        for(int k=0;k<shown;++k)if(rows[k].first==selected)anchor=k;
        for(int k=0;k<shown;++k){
            auto [i,depth]=rows[k];
            auto& o=level.objects[i];
            ui::PushID(i);
            float indent=std::min(depth*12.f*scaleFactor(),ui::GetContentRegionAvail().x*.35f);
            float x=ui::GetCursorPosX()+indent;
            ui::SetCursorPosX(x);
            float row=ui::GetTextLineHeight();
            if(!children[i].empty() && !*sceneFilter){
                if(ui::SmallButton(folded.contains(i)?">":"v")){
                    if(!folded.erase(i))folded.insert(i);
                }
                ui::SameLine();
            }
            ui::SetCursorPosX(x+row+8);
            float space=ui::GetContentRegionAvail().x;
            bool toggle=space>row*4 && !sim && !o.model.empty();
            float len=std::max(16.f,space-(toggle?row+8:0));
            if(ui::Selectable((o.name+"###object").c_str(),selection.contains(i),0,{len,row})){
                if(ui::GetIO().KeyShift && anchor>=0 && !*sceneFilter){
                    for(int t=std::min(anchor,k);t<=std::max(anchor,k);++t)selection.insert(rows[t].first);
                    selected=i;
                }else select(i,ui::GetIO().KeyCtrl,false);
            }
            if(ui::IsItemHovered()&&ui::IsMouseDoubleClicked(0)){select(i);focus();}
            check.mark("row:"+std::to_string(i));
            ui::SetItemTooltip("%s   /   Double-click to focus",o.name.c_str());
            if(toggle){
                ui::SameLine(0,4);
                if(ui::InvisibleButton("visibility",{row,row})){history(level);o.visible=!o.visible;}
                auto a=ui::GetItemRectMin();
                auto b=ui::GetItemRectMax();
                auto* draw=ui::GetWindowDrawList();
                ImVec2 center{a.x+row*.5f,a.y+row*.5f};
                auto c=ui::GetColorU32(ui::IsItemHovered()?rgb(0x75ecda):rgb(0x94a9bb));
                draw->AddEllipse(center,{row*.44f,row*.26f},c);
                if(o.visible)draw->AddCircleFilled(center,row*.13f,c);
                else draw->AddLine({a.x,b.y-2},{b.x,a.y+2},c,1.5f);
                ui::SetItemTooltip(o.visible?"Hide object":"Show object");
            }
            ui::PopID();
        }
'''+s[j:]
s=s.replace('            if(ui::GetContentRegionAvail().x>175*scaleFactor())','            if(ui::GetContentRegionAvail().x>175*scaleFactor())')
s=s.replace('        if (showConsole) {\n            ui::SameLine();','        if (showConsole) {\n            if(ui::GetContentRegionAvail().x>190*scaleFactor())ui::SameLine();')
s=s.replace('margin+w-118*scaleFactor(),bannerPos.y-94','margin+w-108*scaleFactor(),bannerPos.y-94*scaleFactor()')
s=s.replace('        if(argc==1)args.m_type=', '        if(argc==1 || args.m_type==bgfx::RendererType::Count)args.m_type=')
s=s.replace('        if(check.enabled && check.frame==530)','''        if(check.enabled && check.frame==520)
            std::ofstream(engineRoot/"ray.log")<<bool(hit)<<" "<<!contacts.empty()<<"\\n";
        if(check.enabled && check.frame==530)''')
s=s.replace('        if (ui::Button("Import model...", {-1, 0}))','        if (ui::Button("Import model...", {-1, 0}))')
p.write_text(s)
p=Path("Studio/workspace.inl")
s=p.read_text().replace('float x = p.x + w - 134, y = p.y + 72;', 'float x = p.x + w - 196*scaleFactor(), y = p.y + 78*scaleFactor();').replace('if (w > 580)', 'if (w > 715*scaleFactor())')
s=s.replace('                    if (ui::MenuItem("Import model..."))','''                    if(project && ui::MenuItem("Set as startup scene",nullptr,false,!dirty() && fs::is_regular_file(file))){
                        pending=[this]{
                            auto relative=fs::relative(file,project->folder);
                            if(relative.empty()||relative.is_absolute()||*relative.begin()=="..")
                                throw std::runtime_error("Save the scene inside the project first.");
                            auto next=*project;
                            next.level=relative.generic_string();
                            next.save();
                            project=next;
                            message="Startup scene: "+next.level;
                        };
                    }
                    if (ui::MenuItem("Import model..."))''')
p.write_text(s)
p=Path('Scripts/TestStudio.ps1')
s=p.read_text().replace('if((Get-Content "$root/tools.log")','if((Get-Content "$root/ray.log") -ne \'1 1\'){throw \'Expected a physics hit and contacts\'}\nif((Get-Content "$root/tools.log")')
s=s.replace('scene tabs, command palette,','scene tabs, UI scaling, Highland round trip, raycast, contacts, command palette,')
p.write_text(s)

