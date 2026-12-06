#include "bit/protocol.hpp"
using namespace bit::net;
int main() {
    Frame original{Type::ping,0x01020304,{1,2,3}};
    auto h=encode(original);
    if (!h || (*h)[8]!=1 || (*h)[11]!=4) return 1;
    auto f=decode(*h);
    if (!f || f->type!=original.type || f->sequence!=original.sequence ||
        f->payload.size()!=3) return 1;
    auto bad=*h;
    bad[3]=1;
    if (decode(bad)) return 1;
    bad=*h; bad[4]=99;
    if (decode(bad)) return 1;
    bad=*h; bad[6]=255;
    if (decode(bad)) return 1;
    bad=*h; bad[5]=1;
    if (decode(bad)) return 1;
    if (encode({Type::ping,0,{}})) return 1;
    if (encode({Type::ping,1,std::vector<std::uint8_t>(max_payload+1)})) return 1;
    if (!encode({Type::ping,1,std::vector<std::uint8_t>(max_payload)})) return 1;
    return 0;
}
