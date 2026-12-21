    void mainMenu(){
        auto* draw=ui::GetBackgroundDrawList();
        const float w=float(width),h=float(height);
        float s=std::min(w/1120.f,h/640.f),x=64*s,y=h*.5f-246*s;
        auto& a=campaign.accent;
        auto accent=ui::GetColorU32(ImVec4{a[0],a[1],a[2],1});
        auto white=IM_COL32(247,248,255,255), dim=IM_COL32(186,187,220,255), dark=IM_COL32(7,8,26,249);
        draw->AddRectFilledMultiColor({0,0},{w*.74f,h},dark,0,0,dark);
        draw->AddRectFilledMultiColor({0,0},{w*.50f,h},dark,0,0,dark);
        auto label=[&](float dx,float dy,float size,ImU32 color,const std::string& str,float maxWidth=460.f){
            auto* font=ui::GetFont();
            auto fit=maxWidth/std::max(.01f,font->CalcTextSizeA(1,FLT_MAX,0,str.c_str()).x);
            draw->AddText(font,s*std::min(size,fit),{x+dx*s,y+dy*s},color,str.c_str());
        };
        for(int i=0;i<3;i++){
            float l=x+i*13*s;
            draw->AddQuadFilled({l,y+21*s},{l+10*s,y},{l+18*s,y},{l+8*s,y+21*s},accent);
        }
        label(58,1,16,accent,"T I M E   T R I A L");
        label(-4,30,89,white,campaign.title);
        label(1,136,20,dim,campaign.subtitle);
        label(1,210,15,accent,std::format("COURSE   {:02}   /   {:02}",menuChoice+1,campaign.stages.size()));
        auto& stage=campaign.stages[menuChoice];
        label(1,242,35,white,stage.name,274);
        float best=records[stage.path];
        label(1,292,17,dim,best?std::format("Best   {:.2f} s",best):std::format("{} cores    /    No time yet",course->total));
        if(!menuError.empty())label(0,320,16,IM_COL32(255,131,140,255),menuError);
        bool prev=ui::IsKeyPressed(ImGuiKey_LeftArrow),next=ui::IsKeyPressed(ImGuiKey_RightArrow);
        bool start=ui::IsKeyPressed(ImGuiKey_Enter,false);
        ui::SetNextWindowPos({0,0});ui::SetNextWindowSize({w,h});
        ui::Begin("##start",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoBackground|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoDocking);
        auto button=[&](const char* id,float dx,float dy,float bw,float bh,bool highlight=false){
            ImVec2 p{x+dx*s,y+dy*s};
            ui::SetCursorScreenPos(p);
            bool pressed=ui::InvisibleButton(id,{bw*s,bh*s});
            bool hover=ui::IsItemHovered();
            draw->AddRectFilled(p,{p.x+bw*s,p.y+bh*s},highlight?(hover?white:accent):(hover?IM_COL32(71,73,114,252):IM_COL32(36,37,67,238)),7*s);
            label(dx+(bw-ui::GetFont()->CalcTextSizeA(18,FLT_MAX,0,id).x)*.5f,dy+(bh-18)*.5f,18,highlight?IM_COL32(6,14,30,255):white,id);
            return pressed;
        };
        prev|=button("<",288,238,44,46);
        next|=button(">",342,238,44,46);
        check.mark("next choice");
        start|=button("START RUN     /     ENTER",0,351,386,59,true);
        check.mark("launch run");
        if(button(muted?"Sound off":"Sound on",0,422,146,46)){muted=!muted;cue(arcade::Select);}
        if(button("Back to editor    F1",157,422,229,46))stopCourse=true;
        label(0,494,15,dim,"Left / Right    Select course       WASD    Move");
        ui::End();
        if(prev||next){
            int n=int(campaign.stages.size());
            pendingStage=(menuChoice+(next?1:n-1))%n;
            cue(arcade::Select);
        }else if(start){menuOpen=false;cue(arcade::Start);}
    }

