#include "bit/world.hpp"
#include <limits>
#include <string_view>
using namespace bit;
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::string_view mode(argv[1]);
    GameplayAuthority host;
    auto ga=host.apply({1,2,Action::none,0},1);
    auto gb=host.apply({2,3,Action::interact,200},2);
    auto gc=host.apply({2,4,Action::collect,201},2);
    if (!ga || !gb || !gc) return 1;
    auto a=synthetic_world(*ga),b=synthetic_world(*gb),c=synthetic_world(*gc);
    if (mode=="codec") {
        auto wire=encode_world(a);
        if (!wire || wire->size()!=372 || decode_world(*wire)!=a) return 1;
        WorldSnapshot full{1,{}};
        for (std::uint32_t i=0;i<world_limit;++i)
            full.objects.push_back({300+i,1,WorldKind::door,0,{0,0,0}});
        wire=encode_world(full);
        return wire && wire->size()==904 && decode_world(*wire)==full?0:1;
    }
    if (mode=="invalid") {
        auto wire=encode_world(a);
        if (!wire) return 1;
        auto bad=*wire; bad.pop_back();
        if (decode_world(bad)) return 1;
        bad=*wire; bad[7]=255;
        if (decode_world(bad)) return 1;
        bad=*wire; bad[19]=99;
        if (decode_world(bad)) return 1;
        auto s=a; s.objects.push_back(s.objects.front());
        if (encode_world(s)) return 1;
        s=a; s.objects[0].position[0]=std::numeric_limits<float>::infinity();
        if (encode_world(s)) return 1;
        s=a; s.objects[0].generation=0;
        if (encode_world(s)) return 1;
        s=a; s.objects[0].state=2;
        return encode_world(s)?1:0;
    }
    WorldRegistry r;
    if (!r.apply(a,*ga)) return 1;
    if (mode=="consistency") {
        auto wrong=b;
        wrong.objects[1].state=0;
        if (r.apply(wrong,*gb) || r.tick()!=2 || r.find(210)->state!=0) return 1;
        if (!r.apply(b,*gb) || r.find(210)->state!=1) return 1;
        wrong=c; wrong.objects.push_back({201,1,WorldKind::item,1,{0,0,0}});
        if (r.apply(wrong,*gc) || r.tick()!=3) return 1;
        return r.apply(c,*gc) && !r.find(201) && r.find(211)->state==1?0:1;
    }
    if (mode=="lifecycle") {
        auto d=r.apply(b,*gb);
        if (!d || d->despawned!=std::vector<std::uint32_t>{220} || r.find(220)) return 1;
        d=r.apply(c,*gc);
        return d && d->spawned==std::vector<std::uint32_t>{220} &&
            d->despawned==std::vector<std::uint32_t>{201} &&
            r.find(220) && r.find(220)->generation==2?0:1;
    }
    if (mode=="ordering") {
        if (r.apply(a,*ga) || !r.apply(b,*gb)) return 1;
        auto stale=c; stale.objects.back().generation=1;
        if (r.apply(stale,*gc) || r.tick()!=3 || r.find(220)) return 1;
        if (!r.apply(c,*gc) || r.apply(b,*gb)) return 1;
        auto gd=*gc; gd.tick=5;
        auto changed=synthetic_world(gd); changed.objects.back().kind=WorldKind::door;
        return !r.apply(changed,gd) && r.tick()==4?0:1;
    }
    return 2;
}
