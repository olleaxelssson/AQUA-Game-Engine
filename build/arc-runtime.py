from pathlib import Path
def base(f):return Path("build/pre-arcade/"+f).read_text(encoding="utf-8-sig")
s=base('studio.hpp').replace('Pickup, Hazard, Finish','Pickup, Hazard, Finish, Sweeper, Shield, Boost, Checkpoint')
s=s.replace('    float driveSpeed = 10, response = 11;', '''    float driveSpeed = 10, response = 11;
    float travel = 3, period = 3, phase = 0, duration = 4, boost = 1.4f, penalty = 2;''')
s=s.replace('    Vec3 velocity(size_t object) const;', '''    Vec3 velocity(size_t object) const;
    Vec3 position(size_t object) const;
    void moveSensor(size_t object, Vec3 target, float dt);''')
Path("Runtime/include/engine/studio.hpp").write_text(s)
s=base("assets.cpp").replace('        if (o.role == GameRole::Player && !','''        if (o.role >= GameRole::Sweeper && !(o.body==Body::Fixed && o.trigger && o.parent<0 &&
            o.travel>=0 && o.travel<=50 && o.period>=.5f && o.period<=30 && o.phase>=0 && o.phase<=1 &&
            o.duration>=.25f && o.duration<=60 && o.boost>=1 && o.boost<=3 && o.penalty>=0 && o.penalty<=60))
            throw std::runtime_error("Invalid course component: "+o.name);
        if (o.role == GameRole::Player && !''')
s=s.replace('    f << std::setprecision(9) << (game ?','''    const bool extended = std::any_of(objects.begin(), objects.end(), [](const Object& o){return o.role>=GameRole::Sweeper;});
    f << std::setprecision(9) << (extended ? "LEVEL11 " : game ?''')
s=s.replace('        if (o.role == GameRole::Player) f <<','''        if (o.role >= GameRole::Sweeper)
            f << " " << o.travel << " " << o.period << " " << o.phase << " " << o.duration << " " << o.boost << " " << o.penalty;
        if (o.role == GameRole::Player) f <<''')
s=s.replace('version == "LEVEL9" || version == "LEVEL10"', 'version == "LEVEL9" || version == "LEVEL10" || version == "LEVEL11"').replace('if (version == "LEVEL10")','if (version == "LEVEL10" || version == "LEVEL11")').replace('role > int(GameRole::Finish)','role > int(version=="LEVEL11" ? GameRole::Checkpoint : GameRole::Finish)').replace('                o.role = GameRole(role);','''                o.role = GameRole(role);
                if (o.role >= GameRole::Sweeper && !(f >> o.travel >> o.period >> o.phase >> o.duration >> o.boost >> o.penalty))
                    throw std::runtime_error("Missing course component");''')
Path('Runtime/src/assets.cpp').write_text(s)
s=base("physics.cpp").replace('        bool moving = o.body == Body::Dynamic;', '''        bool moving = o.body == Body::Dynamic;
        bool sweeper = o.role == GameRole::Sweeper;''').replace('moving ? JPH::EMotionType::Dynamic : JPH::EMotionType::Static','moving ? JPH::EMotionType::Dynamic : sweeper ? JPH::EMotionType::Kinematic : JPH::EMotionType::Static').replace('moving ? JPH::EActivation::Activate','(moving || sweeper) ? JPH::EActivation::Activate')
s=s.replace('Vec3 Physics::velocity(size_t index) const {','''Vec3 Physics::position(size_t index) const {
    auto id=data->ids.at(index);
    if(id.IsInvalid())throw std::invalid_argument("Expected a body");
    auto p=data->system.GetBodyInterface().GetPosition(id);
    return {float(p.GetX()),float(p.GetY()),float(p.GetZ())};
}
void Physics::moveSensor(size_t index, Vec3 target, float dt) {
    if(data->level.objects.at(index).role!=GameRole::Sweeper || !(dt>0 && dt<=.05f))
        throw std::invalid_argument("Expected a moving course sensor and a valid time step");
    auto& api=data->system.GetBodyInterface();
    auto id=data->ids.at(index);
    api.MoveKinematic(id,j(target),api.GetRotation(id),dt);
}
Vec3 Physics::velocity(size_t index) const {''')
Path('Runtime/src/physics.cpp').write_text(s)
s=base("course.hpp").replace('struct Course {','''inline Vec3 sweepPosition(const Object& o,float seconds) {
    Vec3 p=o.transform.position;
    p.x+=o.travel*std::sin(6.2831853f*(seconds/o.period+o.phase));
    return p;
}
struct Course {''')
s=s.replace('    Level display;', '''    Level display;
    std::vector<size_t> sweepers;
    float shieldLeft=0, boostLeft=0, multiplier=1, grace=0, noticeLeft=0;
    std::string notice;
    unsigned events=0;
    struct SavePoint {
        size_t index=SIZE_MAX;
        Vec3 spawn{};
        std::vector<bool> visible;
        unsigned cores=0;
        float shield=0, speed=0, gain=1;
    } checkpoint;
    void announce(std::string text) {
        notice=std::move(text); noticeLeft=1.1f; ++events;
    }
    void capture(Vec3 p) {
        auto& save=checkpoint;
        save.spawn=p;
        save.visible.clear();
        for(auto& o:display.objects)save.visible.push_back(o.visible);
        save.cores=collected;
        save.shield=shieldLeft;
        save.speed=boostLeft;
        save.gain=multiplier;
    }
    bool resume() {
        auto& save=checkpoint;
        if(save.index==SIZE_MAX || state!=State::Crashed || save.visible.empty())return false;
        for(size_t i=0;i<display.objects.size();++i)display.objects[i].visible=save.visible[i];
        display.objects[player].transform.position=save.spawn;
        elapsed+=display.objects[save.index].penalty;
        collected=save.cores; shieldLeft=save.shield; boostLeft=save.speed; multiplier=save.gain;
        flash=0; grace=.65f; atFinish=false; state=State::Running;
        announce("CHECKPOINT RESTORED");
        return true;
    }
    void step(Physics& world, float x,float z,float dt) {
        drive(world,x,z,dt);
        for(auto i:sweepers)world.moveSensor(i,sweepPosition(display.objects[i],elapsed),dt);
        world.step(dt);
        auto old=checkpoint.index;
        for(auto& event:world.contacts())contact(event);
        auto p=world.position(player);
        if(old!=checkpoint.index)capture(p);
        check(p.y);
    }''')
s=s.replace('                total += o.role', '''                if(o.role==GameRole::Sweeper)sweepers.push_back(i);
                total += o.role''')
s=s.replace('        flash = std::max','''        for(auto t:{&shieldLeft,&boostLeft,&grace,&noticeLeft})*t=std::max(0.f,*t-dt);
        flash = std::max''').replace('float speed = display.objects[player].driveSpeed /','float speed = (boostLeft>0?multiplier:1)*display.objects[player].driveSpeed /')
s=s.replace('        if (o.role == GameRole::Hazard && e.begin)\n            state = State::Crashed;', '''        if((o.role==GameRole::Hazard || o.role==GameRole::Sweeper) && e.begin && grace<=0){
            if(shieldLeft>0){shieldLeft=0; grace=.55f;announce("SHIELD BLOCKED A HIT");}
            else state=State::Crashed;
        }
        if(e.begin && o.visible && o.role==GameRole::Shield){
            shieldLeft=o.duration;o.visible=false;announce("SHIELD ONLINE");
        }
        if(e.begin && o.visible && o.role==GameRole::Boost){
            boostLeft=o.duration;multiplier=o.boost;o.visible=false;announce("SPEED BOOST");
        }
        if(e.begin && o.role==GameRole::Checkpoint){
            auto index=e.a==player?e.b:e.a;
            if(checkpoint.index==SIZE_MAX || o.transform.position.z>display.objects[checkpoint.index].transform.position.z){
                checkpoint.index=index;announce("CHECKPOINT SAVED");
            }
        }''')
Path("Runtime/include/engine/course.hpp").write_text(s)

