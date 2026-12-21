from pathlib import Path
p=Path("Runtime/tests/core.cpp")
s=p.read_text().replace('#include <engine/studio.hpp>', '#include <engine/studio.hpp>\n#include <engine/course.hpp>')
s=s.replace('    Jobs jobs(2);','''    {
        Level course;
        course.objects.resize(4);
        auto& player = course.objects[0];
        player.role = GameRole::Player;
        player.body = Body::Dynamic;
        player.driveSpeed = 12;
        player.response = 17;
        for (size_t i = 1; i < 4; ++i) {
            auto& target = course.objects[i];
            target.body = Body::Fixed;
            target.trigger = true;
            target.role = GameRole(i + 1);
        }
        course.save("trial.level");
        auto saved = Level::load("trial.level");
        std::filesystem::remove("trial.level");
        CHECK(saved.objects[0].driveSpeed == 12 && saved.objects[0].response == 17)
        Course run(saved);
        run.contact({0, 3, true, true});
        run.check(0);
        CHECK(!run.over())
        run.contact({0, 3, false, true});
        run.contact({0, 1, true, true});
        run.contact({0, 1, true, true});
        CHECK(run.collected == 1 && !run.display.objects[1].visible && saved.objects[1].visible)
        run.contact({0, 3, true, true});
        run.check(0);
        CHECK(run.state == Course::State::Finished)
        Course retry(saved);
        retry.contact({0, 2, true, true});
        CHECK(retry.state == Course::State::Crashed && retry.collected == 0)
    }
    Jobs jobs(2);''')
p.write_text(s)
