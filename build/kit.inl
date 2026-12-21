    static void addCourseKit(Level& scene,std::vector<Vec3> gates){
        std::sort(gates.begin(),gates.end(),[](auto a,auto b){return a.z<b.z;});
        float difficulty=float(gates.size()-6);
        for(int i:{0,3}){
            auto p=gates[i];
            auto shield=courseObject(GameRole::Shield,{p.x,.74f,p.z-2.65f});
            shield.duration=2.2f;
            scene.objects.push_back(shield);
            auto sweep=courseObject(GameRole::Sweeper,{0,.7f,p.z+4.25f});
            sweep.travel=4.85f;
            sweep.period=3.45f-difficulty*.35f;
            sweep.phase=i==0?.23f:.71f;
            int parent=int(scene.objects.size());
            scene.objects.push_back(sweep);
            for(int j=-2;j<=2;j++){
                Object stripe;
                stripe.name="Sweep stripe";stripe.parent=parent;stripe.material.color=0x290a24;
                stripe.transform.position={j*.18f,0,-.52f};
                stripe.transform.rotation.z=-.42f;
                stripe.transform.scale={.064f,.78f,.04f};
                scene.objects.push_back(stripe);
            }
            auto pad=gates[i+1];
            auto boost=courseObject(GameRole::Boost,{pad.x,.09f,pad.z+1.12f});
            boost.boost=1.3f+difficulty*.04f;
            boost.duration=1.18f;
            scene.objects.push_back(boost);
            auto cp=courseObject(GameRole::Checkpoint,{0,.08f,pad.z+3.1f});
            scene.objects.push_back(cp);
            for(float side:{-1.f,1.f}){
                Object pole;
                pole.name="Checkpoint beacon";
                pole.transform.position={side*6.05f,1.4f,cp.transform.position.z};
                pole.transform.scale={.18f,2.8f,.18f};
                pole.material.emissive={.12f,2.4f,3.1f};scene.objects.push_back(pole);
            }
        }
    }
