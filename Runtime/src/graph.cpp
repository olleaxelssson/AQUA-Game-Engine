#include <engine/graph.hpp>
#include <engine/log.hpp>
#include <algorithm>

namespace engine {
FrameGraph::Resource FrameGraph::create(std::string name, TextureDesc desc) {
    ENGINE_ASSERT(desc.width > 0 && desc.height > 0);
    resourceList.push_back({std::move(name), desc});
    return Resource(resourceList.size() - 1);
}
FrameGraph::Resource FrameGraph::import(std::string name) {
    resourceList.push_back({std::move(name), {}, true});
    return Resource(resourceList.size() - 1);
}
void FrameGraph::output(Resource r) {
    ENGINE_ASSERT(r < resourceList.size());
    resourceList[r].output = true;
}
uint32_t FrameGraph::pass(std::string name, std::vector<Resource> reads, std::vector<Resource> writes,
                          Execute execute, uint16_t views) {
    auto index = uint32_t(passList.size());
    for (auto r : reads) {
        ENGINE_ASSERT(r < resourceList.size());
        if (!resourceList[r].imported && resourceList[r].writer < 0)
            throw std::logic_error("Pass " + name + " reads " + resourceList[r].name + " before it is written");
    }
    for (auto r : writes) {
        ENGINE_ASSERT(r < resourceList.size());
        auto& info = resourceList[r];
        bool modifies = std::find(reads.begin(), reads.end(), r) != reads.end();
        if (!info.imported && info.writer >= 0 && !modifies)
            throw std::logic_error(info.name + " already has a writer");
        info.writer = int(index); // An imported resource remembers its latest writer.
    }
    ENGINE_ASSERT(views > 0);
    passList.push_back({std::move(name), std::move(reads), std::move(writes), std::move(execute), views});
    return index;
}
const FrameGraph::Plan& FrameGraph::compile() {
    plan = {};
    // Walk back from outputs. A pass is live if a live reader or an output needs something it writes.
    std::vector<bool> live(passList.size()), needed(resourceList.size());
    for (size_t r = 0; r < resourceList.size(); r++)
        needed[r] = resourceList[r].output;
    for (size_t p = passList.size(); p-- > 0;) {
        auto& pass = passList[p];
        for (auto w : pass.writes)
            live[p] = live[p] || needed[w];
        if (!live[p])
            continue;
        for (auto r : pass.reads)
            needed[r] = true;
    }
    std::vector<size_t> lastUse(resourceList.size(), 0);
    for (size_t p = 0; p < passList.size(); p++) {
        if (!live[p]) {
            plan.culled++;
            continue;
        }
        plan.passes.push_back(uint32_t(p));
        plan.views = uint16_t(plan.views + passList[p].views);
        for (auto r : passList[p].reads)
            lastUse[r] = std::max(lastUse[r], p);
        for (auto w : passList[p].writes)
            lastUse[w] = std::max(lastUse[w], p);
    }
    // Assign slots in execution order and free them after their last use.
    plan.slot.assign(resourceList.size(), -1);
    std::vector<bool> busy;
    for (auto p : plan.passes) {
        for (auto w : passList[p].writes) {
            auto& info = resourceList[w];
            if (info.imported || plan.slot[w] >= 0)
                continue;
            int chosen = -1;
            for (size_t s = 0; s < plan.slots.size() && chosen < 0; s++)
                if (!busy[s] && plan.slots[s] == info.desc)
                    chosen = int(s);
            if (chosen < 0) {
                chosen = int(plan.slots.size());
                plan.slots.push_back(info.desc);
                busy.push_back(false);
            }
            busy[chosen] = true;
            plan.slot[w] = chosen;
        }
        for (size_t r = 0; r < resourceList.size(); r++)
            if (plan.slot[r] >= 0 && lastUse[r] == p && !resourceList[r].output)
                busy[plan.slot[r]] = false;
    }
    return plan;
}
} // namespace engine
