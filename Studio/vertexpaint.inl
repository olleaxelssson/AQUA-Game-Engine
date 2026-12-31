    VertexBrush vertexBrush;
    bool paintingEnabled=false, paintChanged=false;
    int paintingObject=-1;
    std::string paintSource;
    std::vector<LitVertex> paintMesh;

    void vertexPanel() {
        if (sim || selected<0 || size_t(selected)>=level.objects.size()) return;
        auto& o=level.objects[selected];
        if (o.model.empty() || o.terrain) return;
        ui::Checkbox("Vertex paint", &paintingEnabled);
        check.mark("vertex paint");
        if (!paintingEnabled) return;
        ui::TextWrapped("Drag on the selected static mesh. Shift smooths, Ctrl restores white. Each stroke saves a new mesh in Content/Painted.");
        ui::ColorEdit4("Paint",vertexBrush.target);
        for(int i=0;i<4;i++) {
            if(i) ui::SameLine();
            ui::Checkbox(i==0?"R":i==1?"G":i==2?"B":"Alpha",&vertexBrush.channel[i]);
        }
        ui::SliderFloat("Radius (m)",&vertexBrush.radius,.01f,20.f,"%.2f",ImGuiSliderFlags_Logarithmic);
        ui::SliderFloat("Strength",&vertexBrush.strength,0,1);
        ui::SliderFloat("Falloff",&vertexBrush.falloff,0,1);
        ui::TextWrapped("Alpha controls cutout coverage. Low density meshes need a wider brush.");
        ui::Separator();
    }
    void vertexPreview(const Matrix& pose) {
        Matrix back;
        bx::mtxInverse(back.m,pose.m);
        std::map<size_t,std::vector<LitVertex>> preview;
        auto& mesh=preview[size_t(selected)];
        mesh=paintMesh;
        for(auto& v:mesh) {
            v.pos=along(pose,v.pos);
            auto n=v.normal;
            auto dotRow=[&](int i){return back.m[i]*n.x+back.m[i+1]*n.y+back.m[i+2]*n.z;};
            v.normal=unit(Vec3{dotRow(0),dotRow(4),dotRow(8)});
            auto t=unit(along(pose,{v.tangent[0],v.tangent[1],v.tangent[2]},0));
            v.tangent[0]=t.x,v.tangent[1]=t.y,v.tangent[2]=t.z;
        }
        gpu->meshes(std::move(preview));
    }
    bool paintVertices(const std::vector<Matrix>& poses,float dt) {
        auto clear=[&]{ paintingObject=-1; paintMesh.clear(); paintChanged=false; };
        if (sim || !terrainShown || !paintingEnabled || selected<0 || size_t(selected)>=poses.size() ||
            level.objects[selected].terrain || level.objects[selected].model.empty()) {
            clear();
            return false;
        }
        auto& o=level.objects[selected];
        if(paintingObject!=selected || paintSource!=o.model || ui::IsKeyPressed(ImGuiKey_Escape)) clear();
        try {
            if(!ui::IsMouseDown(0)) {
                if(paintChanged) {
                    auto dir=fs::absolute("Content/Painted");
                    fs::create_directories(dir);
                    auto path=dir/("Stroke-"+std::to_string(std::chrono::system_clock::now().time_since_epoch().count())+".vpaint");
                    savePaint(path,paintMesh);
                    Level next=level;
                    next.objects[selected].model=path.string();
                    replace(std::move(next),selected);
                }
                clear();
            }
            auto ray=mouseRay();
            if(!ray) return true;
            float distanceHit=0;
            if(gpu->pick(level,poses,mouseEye(),*ray,&distanceHit,nullptr,[&](size_t i){return solo.empty() || solo.contains(i);})!=size_t(selected)) return true;
            Vec3 hit=mouseEye()+*ray*distanceHit;
            aim(camera);
            canvas()->PushClipRect({vx,vy},{vx+vw,vy+vh});
            for(int axis=0;axis<3;axis++) {
                auto edge=[&](int i){
                    float a=vertexBrush.radius*std::cos(i*pi/16), b=vertexBrush.radius*std::sin(i*pi/16);
                    return hit+(axis==0?Vec3{a,b,0}:axis==1?Vec3{a,0,b}:Vec3{0,a,b});
                };
                for(int i=0;i<32;i++) line(edge(i),edge(i+1),IM_COL32(255,215,90,180),1.f);
            }
            canvas()->PopClipRect();
            if(ui::IsMouseClicked(0)) {
                if((o.model[0]=='@' && !findShape(o.model)) || o.impostor || !o.details.empty() || o.model.find("#pose")!=std::string::npos)
                    throw std::runtime_error("Choose a static mesh without explicit LODs, skinning or impostors.");
                paintMesh=readModel(o.model);
                paintingObject=selected;
                paintSource=o.model;
            }
            if(paintingObject>=0)
                paintChanged|=vertexBrush.dab(paintMesh,poses[selected],hit,ui::IsMouseClicked(0)?1.f:dt*12,
                                               ui::GetIO().KeyCtrl,ui::GetIO().KeyShift);
        } catch(const std::exception& e) { clear(); message=e.what(); }
        return true;
    }
