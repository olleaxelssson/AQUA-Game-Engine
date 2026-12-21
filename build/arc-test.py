from pathlib import Path
p=Path("Runtime/src/assets.cpp")
s=p.read_text()
a=s.index('                if (o.role >= GameRole::Sweeper && !(o.body')
b=s.index('if (o.role == GameRole::Player && !(f',a)
s=s[:a]+'                '+s[b:]
p.write_text(s)
p=Path("Runtime/tests/core.cpp")
s=Path("build/pre-arcade/core.cpp").read_text()
a=s.index('    Jobs jobs(2);')
s=s[:a]+'''    {
        Level level;
        level.objects.resize(7);
        auto& v=level.objects;
        v[0].role=GameRole::Player; v[0].body=Body::Dynamic; v[0].model="@sphere";
        for(int i=1;i<=5;i++){v[i].body=Body::Fixed; v[i].trigger=true;v[i].transform.position.z=float(i)*10;}
        v[1].role=GameRole::Pickup; v[2].role=GameRole::Shield; v[3].role=GameRole::Boost;
        v[4].role=GameRole::Checkpoint;v[5].role=GameRole::Finish;
        v[6].role=GameRole::Sweeper;v[6].body=Body::Fixed;v[6].trigger=true;
        v[6].transform.position={-2,0,0};v[6].travel=2;v[6].period=1;
        level.save("sweep.level");
        auto saved=Level::load("sweep.level");
        std::filesystem::remove("sweep.level");
        CHECK(saved.objects[6].travel==2 && saved.objects[6].role==GameRole::Sweeper)
        Physics physics(saved);
        Course run(saved);
        run.contact({0,1,true,true});run.contact({0,2,true,true});run.contact({0,4,true,true});
        run.capture({0,1,40});
        run.contact({0,3,true,true});
        CHECK(run.boostLeft>0 && run.shieldLeft>0)
        run.state=Course::State::Running;
        for(int i=0;i<24;i++)run.step(physics,0,0,1.f/120);
        CHECK(run.shieldLeft==0 && !run.over() && physics.position(6).x>-.3f)
        run.check(-10);
        CHECK(run.resume() && run.collected==1 && run.shieldLeft>0 && run.boostLeft==0)
        CHECK(!run.display.objects[1].visible && run.display.objects[3].visible && run.elapsed>=2)
        CHECK(run.display.objects[0].transform.position.z==40 && level.objects[0].transform.position.z==0)
    }
'''+s[a:]
p.write_text(s)
