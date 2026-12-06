#include "bit/engine.hpp"
#include <iostream>
#include <limits>
#include <string_view>

using namespace bit;
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string_view mode(argv[1]);
    Registry r;
    Snapshot s{1, 1, {{1, ObjectKind::player, "test", std::array<float, 3>{0,0,0}}}};
    auto initial = r.apply(s);
    if (!initial || initial->added != std::vector<std::uint64_t>{1} || r.size()!=1) return 1;
    if (mode == "lifecycle") {
        s.sequence++;
        s.objects[0].name = "changed";
        s.objects.push_back({2, ObjectKind::npc, "npc", std::nullopt});
        auto d = r.apply(s);
        if (!d || d->changed != std::vector<std::uint64_t>{1} ||
            d->added != std::vector<std::uint64_t>{2}) return 1;
        s.sequence++;
        s.objects.erase(s.objects.begin());
        d = r.apply(s);
        return d && d->removed == std::vector<std::uint64_t>{1} && !r.find(1) ? 0 : 1;
    }
    if (mode == "ordering") {
        if (r.apply(s)) return 1;
        s.epoch = 2;
        auto d = r.apply(s);
        if (!d || d->added != d->removed || d->added.size()!=1) return 1;
        s.epoch = 1;
        s.sequence = 99;
        return !r.apply(s) && r.size()==1 ? 0 : 1;
    }
    if (mode == "invalid") {
        s.sequence++;
        s.objects.push_back(s.objects.front());
        if (r.apply(s) || r.size()!=1) return 1;
        s.objects.pop_back();
        s.objects[0].position = std::array<float,3>{0,0,std::numeric_limits<float>::infinity()};
        if (r.apply(s)) return 1;
        s.objects[0].position.reset();
        s.objects[0].name = "";
        if (r.apply(s)) return 1;
        s.objects[0].name = "valid";
        return r.apply(s) && r.find(1) && r.find(1)->name=="valid" ? 0 : 1;
    }
    if (mode == "unavailable") {
        UnavailableSource source;
        return !source.read() && source.kind()==SourceKind::unavailable ? 0 : 1;
    }
    std::cerr << "Unknown test\n";
    return 2;
}
