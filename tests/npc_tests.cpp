#include "bit/npc.hpp"
#include <limits>
#include <string_view>
using namespace bit;
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::string_view mode(argv[1]);
    auto a=synthetic_npcs(2);
    auto b=synthetic_npcs(3);
    auto c=synthetic_npcs(4);
    if (mode=="codec") {
        auto bytes=encode_npcs(a);
        if (!bytes || bytes->size()!=96 || (*bytes)[3]!=2 || (*bytes)[7]!=2)
            return 1;
        auto decoded=decode_npcs(*bytes);
        if (!decoded || *decoded!=a) return 1;
        NpcSnapshot empty{1,{}};
        auto wire=encode_npcs(empty);
        if (!wire || decode_npcs(*wire)!=empty) return 1;
        NpcSnapshot full{1,{}};
        for (std::uint32_t i=0;i<npc_limit;++i) {
            auto n=a.actors[0]; n.id=100+i; full.actors.push_back(n);
        }
        wire=encode_npcs(full);
        return wire && wire->size()==888 && decode_npcs(*wire)==full?0:1;
    }
    if (mode=="invalid") {
        auto bytes=encode_npcs(a);
        if (!bytes) return 1;
        auto bad=*bytes; bad.pop_back();
        if (decode_npcs(bad)) return 1;
        bad=*bytes; bad[7]=255;
        if (decode_npcs(bad)) return 1;
        bad=*bytes; bad[43]=255;
        if (decode_npcs(bad)) return 1;
        auto invalid=a; invalid.actors.push_back(a.actors.front());
        if (encode_npcs(invalid)) return 1;
        invalid=a; invalid.actors[0].position[0]=std::numeric_limits<float>::quiet_NaN();
        if (encode_npcs(invalid)) return 1;
        invalid=a; invalid.actors[0].id=2;
        if (encode_npcs(invalid)) return 1;
        invalid=a; invalid.actors[0].generation=0;
        if (encode_npcs(invalid)) return 1;
        invalid=a; invalid.actors.resize(npc_limit+1,a.actors[0]);
        return encode_npcs(invalid)?1:0;
    }
    NpcRegistry r;
    auto d=r.apply(a);
    if (!d || d->spawned!=std::vector<std::uint32_t>{100,101}) return 1;
    if (mode=="lifecycle") {
        d=r.apply(b);
        if (!d || d->despawned!=std::vector<std::uint32_t>{101} ||
            d->updated!=std::vector<std::uint32_t>{100} || r.sample(101,0.5f)) return 1;
        d=r.apply(c);
        auto actor=r.sample(101,0.f);
        return d && d->spawned==std::vector<std::uint32_t>{101} &&
            actor && actor->generation==2 && r.size()==2?0:1;
    }
    if (mode=="ordering") {
        if (r.apply(a) || !r.apply(b)) return 1;
        auto stale=c; stale.actors[1].generation=1;
        if (r.apply(stale) || r.tick()!=3 || r.size()!=1) return 1;
        if (!r.apply(c)) return 1;
        auto replacement=c; replacement.tick++; replacement.actors[1].generation++;
        d=r.apply(replacement);
        return d && d->spawned==std::vector<std::uint32_t>{101} &&
            d->despawned==d->spawned && !r.apply(c)?0:1;
    }
    if (mode=="interpolation") {
        b.actors[0].position[0]=10.f;
        b.actors[0].yaw=358.f;
        b.actors[0].animation.phase=0.8f;
        if (!r.apply(b)) return 1;
        auto mid=r.sample(100,0.5f);
        auto end=r.sample(100,2.f);
        return mid && end && mid->position[0]==6.f && mid->yaw==0.f &&
            end->position[0]==10.f && !r.sample(100,std::numeric_limits<float>::infinity())
            ?0:1;
    }
    return 2;
}
