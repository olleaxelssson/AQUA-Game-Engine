// What the test programs share: checks, small objects and levels, steps, files, and the list of tests.
#pragma once
#include <engine/component.hpp>
#include <engine/math.hpp>
#include <engine/studio.hpp>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
using namespace engine;
namespace fs = std::filesystem;
[[noreturn]] inline void failed(int line, const char* what) { throw std::runtime_error("Failed line " + std::to_string(line) + " " + what); }
#ifndef CHECK // Stops the test at the first thing that is wrong. Also right with ; after it.
#define CHECK(x)                                                                                             \
    {                                                                                                        \
        if (!(x))                                                                                            \
            failed(__LINE__, #x);                                                                            \
    }
#endif
bool rejects(auto action) {
    try {
        action();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}
inline Object thing(const std::string& name, Vec3 at = {}, Vec3 scale = {1, 1, 1}, Body body = Body::None, std::vector<Component> parts = {}) {
    Object o;
    o.name = name, o.transform.position = at, o.transform.scale = scale, o.body = body, o.components = std::move(parts);
    return o;
}
inline bool near(Vec3 a, Vec3 b, float by = .02f) { return length(a - b) < by; }
void steps(auto& world, int count, auto*... who) { // Physics, or Components with or without a character.
    for (int i = 0; i < count; i++)
        world.step(1 / 120.f, who...);
}
inline fs::path freshFolder(const fs::path& name) {
    const auto root = fs::absolute(name);
    fs::remove_all(root), fs::create_directories(root);
    return root;
}
inline void write(const fs::path& file, const std::string& bytes) { std::ofstream(file, std::ios::binary) << bytes; }
// The level as it comes back from a file.
inline Level saved(const Level& level, const char* file = "saved.level") {
    level.save(file);
    auto back = Level::load(file);
    fs::remove(file);
    return back;
}
// Runs the tests that the arguments name, from argument first on. None: all of them. The result is for main.
inline int runTests(int argc, char** argv, int first, std::initializer_list<std::pair<const char*, std::function<void()>>> tests) {
    std::cout << std::unitbuf; // Shows the last passed test when one crashes.
    int bad = 0;
    for (auto& [name, test] : tests)
        if (argc <= first || std::any_of(argv + first, argv + argc, [&](std::string_view a) { return a == name; }))
            try {
                test(), std::cout << name << " passed\n";
            } catch (const std::exception& e) {
                bad++, std::cerr << name << ": " << e.what() << "\n";
            }
    return bad != 0;
}
