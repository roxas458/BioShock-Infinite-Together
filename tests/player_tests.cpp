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
        a.appearance={3,4};
        a.body_yaw=72.f;
        a.animation={Motion::run,0.75f,1.5f};
        auto bytes=encode_player(a);
        if (!bytes || bytes->size()!=player_payload_size || (*bytes)[3]!=2 || (*bytes)[7]!=1) return 1;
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
    if (mode=="appearance") {
        auto invalid=a;
        invalid.appearance.model=0;
        if (encode_player(invalid)) return 1;
        invalid=a; invalid.appearance.variant=16;
        if (encode_player(invalid)) return 1;
        invalid=a; invalid.body_yaw=360.f;
        if (encode_player(invalid)) return 1;
        PlayerTrack track(2);
        b.appearance={2,1};
        b.animation={Motion::run,0.5f,1.f};
        if (!track.accept(a) || !track.accept(b)) return 1;
        auto left=track.sample(0.49f),right=track.sample(0.5f);
        auto blend=track.animation_blend(0.5f);
        return left && right && blend && left->appearance==a.appearance &&
            right->appearance==b.appearance && blend->from==b.animation &&
            blend->to==b.animation?0:1;
    }
    if (mode=="animation_invalid") {
        auto bad=a;
        bad.animation.motion=static_cast<Motion>(255);
        if (encode_player(bad)) return 1;
        bad=a; bad.animation.phase=-0.1f;
        if (encode_player(bad)) return 1;
        bad=a; bad.animation.rate=5.f;
        if (encode_player(bad)) return 1;
        bad=a; bad.animation.phase=std::numeric_limits<float>::quiet_NaN();
        if (encode_player(bad)) return 1;
        auto bytes=encode_player(a);
        if (!bytes) return 1;
        (*bytes)[43]=255;
        return decode_player(*bytes)?1:0;
    }
    if (mode=="animation_blend") {
        a.animation={Motion::walk,0.75f,1.f};
        b.animation={Motion::run,0.25f,2.f};
        a.body_yaw=350.f; b.body_yaw=10.f;
        PlayerTrack track(2);
        if (!track.accept(a) || !track.accept(b)) return 1;
        auto blend=track.animation_blend(0.25f);
        auto mid=track.sample(0.5f);
        if (!blend || !mid || blend->from!=a.animation || blend->to!=b.animation ||
            blend->weight!=0.25f || mid->body_yaw!=0.f ||
            track.animation_blend(std::numeric_limits<float>::quiet_NaN())) return 1;
        b.animation.motion=Motion::walk;
        PlayerTrack cycle(2);
        if (!cycle.accept(a) || !cycle.accept(b)) return 1;
        // Exact half-cycle is ambiguous; use a shorter wrap instead.
        a.animation.phase=0.875f; b.animation.phase=0.125f;
        PlayerTrack wrap(2);
        if (!wrap.accept(a) || !wrap.accept(b)) return 1;
        auto sampled=wrap.animation_blend(0.5f);
        if (!sampled || sampled->from!=sampled->to ||
            sampled->to.phase!=0.f || sampled->to.rate!=1.5f) return 1;
        a.animation={Motion::jump,0.875f,1.f};
        b.animation={Motion::jump,0.125f,1.f};
        PlayerTrack jump(2);
        if (!jump.accept(a) || !jump.accept(b)) return 1;
        auto j=jump.sample(0.5f);
        return j && j->animation.phase==0.5f?0:1;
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
