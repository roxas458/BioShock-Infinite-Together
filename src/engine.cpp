#include "bit/engine.hpp"
#include <cmath>

namespace bit {
namespace {
bool valid(const Object& object) {
    if (!object.id || object.name.empty() || object.name.size() > 128)
        return false;
    switch (object.kind) {
        case ObjectKind::unknown: case ObjectKind::player:
        case ObjectKind::npc: case ObjectKind::companion:
        case ObjectKind::world_object: break;
        default: return false;
    }
    for (unsigned char ch : object.name)
        if (ch < 32 || ch == 127) return false;
    if (object.position)
        for (float v : *object.position)
            if (!std::isfinite(v)) return false;
    return true;
}
bool equal(const Object& a, const Object& b) {
    return a.kind == b.kind && a.name == b.name && a.position == b.position;
}
}
std::optional<Delta> Registry::apply(const Snapshot& snapshot) {
    if (!snapshot.epoch || !snapshot.sequence || snapshot.objects.size() > 4096)
        return std::nullopt;
    if (initialized_ && (snapshot.epoch < epoch_ ||
        (snapshot.epoch == epoch_ && snapshot.sequence <= sequence_)))
        return std::nullopt;
    std::map<std::uint64_t, Object> next;
    for (const auto& object : snapshot.objects)
        if (!valid(object) || !next.emplace(object.id, object).second)
            return std::nullopt;
    Delta delta;
    const bool reset = initialized_ && snapshot.epoch != epoch_;
    for (const auto& [id, object] : next) {
        auto old = objects_.find(id);
        if (reset || old == objects_.end()) delta.added.push_back(id);
        else if (!equal(old->second, object)) delta.changed.push_back(id);
    }
    for (const auto& [id, object] : objects_)
        if (reset || !next.contains(id)) delta.removed.push_back(id);
    objects_.swap(next);
    epoch_ = snapshot.epoch;
    sequence_ = snapshot.sequence;
    initialized_ = true;
    return delta;
}
const Object* Registry::find(std::uint64_t id) const noexcept {
    auto entry = objects_.find(id);
    return entry == objects_.end() ? nullptr : &entry->second;
}
}
