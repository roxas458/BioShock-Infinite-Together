#include "bit/player.hpp"
#include <limits>
#include <string_view>
using namespace bit;
int main(int argc,char** argv) {
    if (argc!=2) return 2;
    std::string_view mode(argv[1]);
    PlayerState a{2,1,{0,10,20},350,-10};
    PlayerState b{2,2,{10,20,30},10,10};
    if (mode=="codec") {
        auto bytes=encode_player(a);
        if (!bytes || bytes->size()!=28 || (*bytes)[3]!=2 || (*bytes)[7]!=1) return 1;
        auto state=decode_player(*bytes);
        if (!state || *state!=a) return 1;
        bytes->pop_back();
        return decode_player(*bytes)?1:0;
    }
    if (mode=="invalid") {
        auto bytes=encode_player(a);
        if (!bytes) return 1;
        (*bytes)[3]=3;
        if (decode_player(*bytes)) return 1;
        a.position[0]=std::numeric_limits<float>::quiet_NaN();
        if (encode_player(a)) return 1;
        a=b; a.yaw=360;
        if (encode_player(a)) return 1;
        a=b; a.pitch=91;
        if (encode_player(a)) return 1;
        a=b; a.tick=0;
        return encode_player(a)?1:0;
    }
    PlayerTrack track(2);
    if (mode=="ordering") {
        if (track.latest() || !track.accept(a) || track.accept(a)) return 1;
        auto other=b; other.id=1;
        return !track.accept(other) && track.accept(b) && !track.accept(a) &&
            track.latest() && *track.latest()==b?0:1;
    }
    if (mode=="interpolation") {
        if (track.sample(0.5f) || !track.accept(a) || !track.accept(b)) return 1;
        auto mid=track.sample(0.5f);
        auto start=track.sample(-1.f);
        auto end=track.sample(2.f);
        return mid && start && end && mid->position==std::array<float,3>{5,15,25} &&
            mid->yaw==0.f && mid->pitch==0.f && start->position==a.position &&
            end->position==b.position && !track.sample(std::numeric_limits<float>::infinity())?0:1;
    }
    return 2;
}
