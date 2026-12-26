#include <engine/brain.hpp>
#include <engine/log.hpp>
#include <engine/recorder.hpp>
#include <engine/studio.hpp>
#include <cstring>
namespace engine {
void Recorder::add(Components& world, const Camera& eye) {
    const size_t step = frames.empty() ? begin : last() + 1;
    if (frames.empty())
        lines = logCount();
    auto& f = frames.emplace_back();
    f.whole = step % apart == 0 || frames.size() == 1;
    f.eye = now.eye = eye;
    world.physics().matrices(poses);
    f.objects = poses.size();
    now.poses.resize(poses.size(), Matrix{{NAN}}); // Not equal to any place.
    for (size_t i = 0; i < poses.size(); i++)
        if (f.whole || std::memcmp(&poses[i], &now.poses[i], sizeof(Matrix))) {
            const auto& m = poses[i].m;
            f.moved.push_back({uint32_t(i), {m[0], m[1], m[2], m[4], m[5], m[6], m[8], m[9], m[10], m[12], m[13], m[14]}});
        }
    std::swap(now.poses, poses);
    auto differs = [&](auto& was, auto is, auto& put) {
        if (f.whole || was != is)
            put = is, was = std::move(is);
    };
    differs(now.hidden, world.hidden(), f.hidden);
    differs(now.channels, world.channels(), f.channels);
    differs(now.kept, world.kept(), f.kept);
    for (auto& [i, motion] : world.motions())
        if (motion.moves())
            f.motions[i] = motion;
    f.bytes = sizeof(Frame) + f.moved.size() * sizeof(Frame::Moved) + (f.hidden ? f.hidden->size() * 40 : 0) + (f.channels ? f.channels->size() * 40 : 0) + (f.kept ? f.kept->size() * 96 : 0);
    for (auto& [i, m] : f.motions)
        f.bytes += sizeof(Motion) + (m.layers.size() + m.parts.size()) * 160 + (m.nodes.size() + m.plants.size() + m.reaches.size() + m.turns.size()) * 64;
    f.moved.shrink_to_fit();
    used += f.bytes;

    auto tell = [&](Event e) { e.step = step, used += sizeof(Event) + e.text.size(), all.push_back(std::move(e)); };
    for (auto& h : std::exchange(fresh, {})) {
        if (h.kind == Happening::Kept) { // A clock changes in each step: one event for half a second of it.
            auto [it, first] = counts.try_emplace(h.text, step, dropped + all.size());
            if (!first && step - it->second.first < 30 && it->second.second >= dropped) {
                all[it->second.second - dropped].value = h.value;
                continue;
            }
            it->second = {step, dropped + all.size()};
        }
        static constexpr Event::Kind kinds[]{Event::Channel, Event::Kept, Event::Shown, Event::Clip, Event::Touch, Event::Sound}; // As Happening::Kind.
        tell({.kind = kinds[h.kind], .step = step, .object = h.object, .other = h.other, .value = h.value, .text = std::move(h.text)});
    }
    for (auto& [who, mind] : world.minds()->minds) {
        int part = -1; // The last one that works is the deepest of the way that it chose.
        for (size_t k = 0; k < mind.nodes.size(); k++)
            if (mind.nodes[k] == Minds::Mind::Goes || mind.nodes[k] == Minds::Mind::Works)
                part = int(k);
        if (auto [it, first] = thoughts.try_emplace(who, -1); it->second != part)
            it->second = part, part >= 0 ? tell({.kind = Event::Thought, .step = step, .object = who, .value = float(part)}) : void();
    }
    if (const auto count = logCount(); count != lines) {
        const auto history = logHistory();
        for (size_t k = history.size() - std::min(size_t(count - lines), history.size()); k < history.size(); k++)
            tell({.kind = Event::Log, .step = step, .value = float(history[k].severity), .text = history[k].text});
        lines = count;
    }
    world.tell(&fresh);

    while (used > limit) { // Up to the next whole one, because the others need it.
        size_t next = 1;
        while (next < frames.size() && !frames[next].whole)
            next++;
        if (next >= frames.size())
            break;
        for (size_t k = 0; k < next; k++)
            used -= frames[k].bytes;
        frames.erase(frames.begin(), frames.begin() + ptrdiff_t(next)), begin += next;
        while (!all.empty() && all.front().step < begin)
            used -= sizeof(Event) + all.front().text.size(), all.pop_front(), dropped++;
    }
}
Recorder::Moment Recorder::at(size_t step) const {
    if (frames.empty() || step < first() || step > last())
        throw std::out_of_range("This step is not recorded");
    size_t k = step - begin;
    while (!frames[k].whole)
        k--;
    Moment out;
    for (; k <= step - begin; k++) {
        auto& f = frames[k];
        out.poses.resize(f.objects);
        for (auto& [i, m] : f.moved)
            out.poses[i] = {{m[0], m[1], m[2], 0, m[3], m[4], m[5], 0, m[6], m[7], m[8], 0, m[9], m[10], m[11], 1}};
        if (f.hidden)
            out.hidden = *f.hidden;
        if (f.channels)
            out.channels = *f.channels;
        if (f.kept)
            out.kept = *f.kept;
    }
    out.motions = frames[step - begin].motions, out.eye = frames[step - begin].eye;
    return out;
}
} // namespace engine
