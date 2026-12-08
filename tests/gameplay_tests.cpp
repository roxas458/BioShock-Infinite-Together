#include "bit/gameplay.hpp"
#include <string_view>
using namespace bit;
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::string_view mode(argv[1]);
    GameplayAuthority host;
    GameplayRequest r{2,2,Action::interact,200};
    if (mode=="codec") {
        auto bytes=encode_gameplay_request(r);
        if (!bytes || bytes->size()!=16 || decode_gameplay_request(*bytes)!=r) return 1;
        auto s=host.apply(r,2);
        if (!s) return 1;
        auto wire=encode_gameplay(*s);
        return wire && wire->size()==36 && decode_gameplay(*wire)==*s?0:1;
    }
    if (mode=="validation") {
        auto b=encode_gameplay_request(r);
        if (!b) return 1;
        (*b)[11]=255;
        if (decode_gameplay_request(*b)) return 1;
        b->pop_back();
        if (decode_gameplay_request(*b)) return 1;
        if (encode_gameplay_request({2,2,Action::none,200})) return 1;
        if (encode_gameplay_request({2,2,Action::collect,209})) return 1;
        auto s=host.apply(r,2);
        if (!s) return 1;
        s->inventory_count[1]=1;
        if (encode_gameplay(*s)) return 1;
        s->inventory_count[1]=0; s->shared_switch=2;
        return encode_gameplay(*s)?1:0;
    }
    if (mode=="authority") {
        if (host.apply(r,1)) return 1;
        auto s=host.apply(r,2);
        if (!s || s->shared_switch!=1 || s->interaction_count[1]!=1) return 1;
        if (host.apply(r,2)) return 1;
        auto stale=r; stale.tick=1;
        if (host.apply(stale,2)) return 1;
        auto next=host.apply({2,3,Action::none,0},2);
        return next && next->shared_switch==1 && next->interaction_count[1]==1?0:1;
    }
    if (mode=="contested") {
        auto a=host.apply({1,2,Action::collect,201},1);
        auto b=host.apply({2,2,Action::collect,201},2);
        if (!a || !b || a->outcome!=Outcome::accepted ||
            b->outcome!=Outcome::unavailable || b->inventory_count[0]!=1 ||
            b->inventory_count[1]!=0 || b->collected_mask!=1) return 1;
        auto c=host.apply({2,3,Action::collect,202},2);
        return c && c->outcome==Outcome::accepted && c->collected_mask==3 &&
            c->inventory_count[1]==1 && c->interaction_count[1]==1?0:1;
    }
    if (mode=="shared") {
        auto a=host.apply({1,2,Action::interact,200},1);
        auto b=host.apply({2,2,Action::none,0},2);
        auto c=host.apply({2,3,Action::interact,200},2);
        return a && b && c && a->shared_switch==1 && b->shared_switch==1 &&
            c->shared_switch==0 && c->interaction_count[0]==1 &&
            c->interaction_count[1]==1?0:1;
    }
    return 2;
}
