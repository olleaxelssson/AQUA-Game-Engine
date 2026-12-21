from pathlib import Path
def base(f):return Path('build/before-game/'+f).read_text(encoding="utf-8-sig")
s=base("studio.hpp").replace('struct Object {','enum class GameRole { None, Player, Pickup, Hazard, Finish };\nstruct Object {').replace('    bool trigger = false;', '    bool trigger = false;\n    GameRole role = GameRole::None;').replace('    void impulse(size_t object, Vec3 impulse);','    void impulse(size_t object, Vec3 impulse);\n    Vec3 velocity(size_t object) const;')
Path("Runtime/include/engine/studio.hpp").write_text(s)
s=base("assets.cpp").replace('    f << std::setprecision(9) << "LEVEL9 "','''    const bool game = std::any_of(objects.begin(), objects.end(), [](const Object& o){ return o.role != GameRole::None; });
    f << std::setprecision(9) << (game ? "LEVEL10 " : "LEVEL9 ")''').replace('<< o.collides << " " << o.trigger << "\\n";','''<< o.collides << " " << o.trigger;
        if (game) f << " " << int(o.role);
        f << "\\n";''').replace('bool layered = version == "LEVEL9",','bool layered = version == "LEVEL9" || version == "LEVEL10",').replace('            o.layer = uint8_t(layer);','''            o.layer = uint8_t(layer);
            if (version == "LEVEL10") {
                int role;
                if (!(f >> role) || role < 0 || role > int(GameRole::Finish))
                    throw std::runtime_error("Invalid game role");
                o.role = GameRole(role);
            }''')
Path("Runtime/src/assets.cpp").write_text(s)
s=base("physics.cpp").replace('void Physics::impulse(size_t index, Vec3 v) {','''Vec3 Physics::velocity(size_t index) const {
    if (data->level.objects.at(index).body != Body::Dynamic)
        throw std::invalid_argument("Expected dynamic body");
    auto v = data->system.GetBodyInterface().GetLinearVelocity(data->ids.at(index));
    return {v.GetX(), v.GetY(), v.GetZ()};
}
void Physics::impulse(size_t index, Vec3 v) {''')
Path("Runtime/src/physics.cpp").write_text(s)
