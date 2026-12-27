// Motion capture in the text form of Biovision, .bvh, as a GLB in memory: gltf.cpp then reads it like any other. It has bones and one clip.
#include "internal.hpp"
#include <engine/animation.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <sstream>
namespace engine {
namespace {
struct Joint {
    std::string name, below; // below: its children, as a list.
    int parent = -1;
    Vec3 offset;
    std::vector<int> channels; // 0 to 2: a place along x, y and z. 3 to 5: a turn about them.
};
struct Bones {
    std::istringstream file;
    std::vector<Joint> joints;
    float lowest = 0; // In the rest pose, from the first joint.
    void expect(const char* what) {
        std::string token;
        if (!(file >> token) || token != what)
            throw std::runtime_error(std::format("it needs {} in place of {}", what, token.empty() ? "its end" : token));
    }
    // From RaZ, loadJoint in BvhFormat.cpp, MIT, (c) 2016-2026 Romain Milbert. See Docs/Borrowed-code.md.
    void loadJoint(int parent, float high) {
        const int current = int(joints.size());
        if (current > 1000)
            throw std::runtime_error("it has too many joints");
        joints.emplace_back().parent = parent;
        std::string token;
        std::getline(file >> std::ws, token);
        const auto brace = token.find('{'); // Some programs write it on this line.
        if (brace != token.npos) {
            file.seekg(-std::streamoff(token.size() - brace) - (file.eof() ? 0 : 1), std::ios::cur);
            token.resize(brace);
        }
        for (char c : token)
            if (c != '\r')
                joints.back().name += c == '"' || c == '\\' || (c >= 0 && c < ' ') ? '_' : c;
        joints.back().name.resize(joints.back().name.find_last_not_of(' ') + 1);
        if (parent >= 0)
            joints[size_t(parent)].below += (joints[size_t(parent)].below.empty() ? "" : ",") + std::to_string(current);
        expect("{"), expect("OFFSET");
        Vec3 offset;
        file >> offset.x >> offset.y >> offset.z;
        joints.back().offset = offset;
        if (parent >= 0)
            high += offset.y, lowest = std::min(lowest, high);
        expect("CHANNELS");
        size_t count = 0;
        if (!(file >> count) || count > 6)
            throw std::runtime_error("a joint has a wrong number of channels");
        for (size_t i = 0; i < count; i++) {
            file >> token;
            const bool place = token.ends_with("position"), turn = token.ends_with("rotation");
            const int way = token.empty() ? -1 : token[0] - 'X';
            if ((!place && !turn) || way < 0 || way > 2)
                throw std::runtime_error("it has an unknown channel " + token);
            joints.back().channels.push_back(way + (turn ? 3 : 0));
        }
        while (file >> token && token != "}") {
            if (token == "JOINT")
                loadJoint(current, high);
            else if (token == "End") {
                expect("Site"), expect("{"), expect("OFFSET");
                file >> offset.x >> offset.y >> offset.z;
                lowest = std::min(lowest, high + offset.y);
                expect("}");
            } else
                throw std::runtime_error("it has an unknown part " + token);
        }
        if (!file)
            throw std::runtime_error("it ends too early");
    }
};
} // namespace
std::string glbFromBvh(const std::string& path) {
    try {
        const auto text = readFile(path);
        Bones bones{std::istringstream(text), {}};
        auto& [file, joints, lowest] = bones;
        file.imbue(std::locale::classic());
        bones.expect("HIERARCHY"), bones.expect("ROOT"), bones.loadJoint(-1, 0);
        // Many files name a joint, and not the bone below it.
        if (std::ranges::any_of(joints, [](auto& j) { return j.name.ends_with("Knee"); }))
            for (auto& j : joints)
                for (auto [joint, bone] : {std::pair{"Shoulder", "Arm"}, {"Collar", "Shoulder"}, {"Elbow", "ForeArm"}, {"Wrist", "Hand"}, {"Hip", "UpLeg"}, {"Knee", "Leg"}, {"Ankle", "Foot"}})
                    if (j.name == std::string("Left") + joint || j.name == std::string("Right") + joint) {
                        j.name.replace(j.name.size() - std::strlen(joint), std::string::npos, bone);
                        break;
                    }
        size_t frames = 0, channels = 0;
        float step = 0;
        bones.expect("MOTION"), bones.expect("Frames:"), file >> frames, bones.expect("Frame"), bones.expect("Time:"), file >> step;
        for (auto& j : joints)
            channels += j.channels.size();
        if (!file || !frames || !(step > 0 && step < 1000) || !channels || frames > text.size() / channels) // Each number takes a letter or more.
            throw std::runtime_error("it has no motion");
        // The figure stands on the ground, and its way starts at the middle.
        joints[0].offset = {0, -lowest, 0};
        std::vector<float> times(frames);
        std::vector<Vec3> way(frames);
        std::vector<std::vector<Quat>> turns(joints.size(), std::vector<Quat>(frames));
        for (size_t f = 0; f < frames; f++) {
            times[f] = float(f) * step;
            for (size_t i = 0; i < joints.size(); i++)
                for (int c : joints[i].channels) {
                    float v = 0;
                    if (!(file >> v) || !std::isfinite(v))
                        throw std::runtime_error(std::format("frame {} is damaged", f + 1));
                    if (c < 3 && i == 0) // The other joints keep their place.
                        (&way[f].x)[c] = v;
                    else if (c >= 3)
                        turns[i][f] = turns[i][f] * Quat::axis({c == 3 ? 1.f : 0.f, c == 4 ? 1.f : 0.f, c == 5 ? 1.f : 0.f}, v * pi / 180);
                }
        }
        const Vec3 start{way[0].x, 0, way[0].z};
        for (auto& p : way)
            p = p - start;
        std::string bin, nodes, views, accessors, samplers, targets;
        auto list = [&](const auto& v, const char* type) {
            const auto size = v.size() * sizeof(v[0]);
            const auto comma = views.empty() ? "" : ",";
            views += std::format("{}{{\"buffer\":0,\"byteOffset\":{},\"byteLength\":{}}}", comma, bin.size(), size);
            accessors += std::format("{}{{\"bufferView\":{},\"componentType\":5126,\"count\":{},\"type\":\"{}\"}}", comma, std::ranges::count(views, '{') - 1, v.size(), type);
            bin.append(reinterpret_cast<const char*>(v.data()), size);
        };
        auto track = [&](size_t node, const char* what) { // The values are in the last list.
            const auto n = std::ranges::count(views, '{') - 1;
            samplers += std::format("{}{{\"input\":0,\"output\":{}}}", samplers.empty() ? "" : ",", n);
            targets += std::format("{}{{\"sampler\":{},\"target\":{{\"node\":{},\"path\":\"{}\"}}}}", targets.empty() ? "" : ",", n - 1, node, what);
        };
        list(times, "SCALAR");
        for (size_t i = 0; i < joints.size(); i++) {
            const auto& j = joints[i];
            nodes += std::format("{}{{\"name\":\"{}\",\"translation\":[{},{},{}]{}}}", i ? "," : "", j.name, j.offset.x, j.offset.y, j.offset.z, j.below.empty() ? "" : ",\"children\":[" + j.below + "]");
            if (i == 0 && std::ranges::any_of(j.channels, [](int c) { return c < 3; }))
                list(way, "VEC3"), track(0, "translation");
            list(turns[i], "VEC4"), track(i, "rotation");
        }
        std::string name = std::filesystem::path(path).stem().string();
        std::ranges::replace_if(name, [](char c) { return c == '"' || c == '\\' || (c >= 0 && c < ' '); }, '_');
        return glbOf(std::format("{{\"asset\":{{\"version\":\"2.0\",\"generator\":\"AQUA from BVH\"}},\"scene\":0,\"scenes\":[{{\"nodes\":[0]}}],\"nodes\":[{}],\"bufferViews\":[{}],\"accessors\":[{}],\"animations\":[{{\"name\":\"{}\",\"samplers\":[{}],\"channels\":[{}]}}],\"buffers\":[{{\"byteLength\":{}}}]}}",
                                 nodes, views, accessors, name, samplers, targets, bin.size()), bin);
    } catch (const std::exception& e) {
        throw std::runtime_error("Cannot read " + path + ": " + e.what());
    }
}
} // namespace engine
