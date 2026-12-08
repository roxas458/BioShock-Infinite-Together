#include "bit/protocol.hpp"
#include "bit/player.hpp"
#include "bit/npc.hpp"
#include "bit/gameplay.hpp"
#include "bit/world.hpp"
static_assert(bit::world_header_size + bit::world_limit * bit::world_record_size <= bit::net::max_payload);
static_assert(bit::npc_header_size + bit::npc_limit * bit::npc_record_size <= bit::net::max_payload);
#include <array>
#include <chrono>
#include <string>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
using Socket = SOCKET;
using AddrLen = int;
constexpr Socket invalid = INVALID_SOCKET;
void close_socket(Socket s) { closesocket(s); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using Socket = int;
using AddrLen = socklen_t;
constexpr Socket invalid = -1;
void close_socket(Socket s) { close(s); }
#endif

struct Network {
    Network() {
#ifdef _WIN32
        WSADATA data{};
        if (WSAStartup(MAKEWORD(2, 2), &data) != 0)
            throw std::runtime_error("WSAStartup failed");
#endif
    }
    ~Network() {
#ifdef _WIN32
        WSACleanup();
#endif
    }
};

struct Handle {
    Socket value;
    explicit Handle(Socket s) : value(s) {
        if (s == invalid) throw std::runtime_error("socket operation failed");
    }
    ~Handle() { close_socket(value); }
    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;
};

void timeout(Socket s) {
#ifdef _WIN32
    DWORD duration = 5000;
#else
    timeval duration{5, 0};
#endif
    const auto* p = reinterpret_cast<const char*>(&duration);
    if (setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, p, sizeof(duration)) != 0 ||
        setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, p, sizeof(duration)) != 0)
        throw std::runtime_error("socket timeout configuration failed");
}

using namespace bit::net;
bool transfer(Socket s, std::uint8_t* data, std::size_t length, bool sending) {
    std::size_t done = 0;
    while (done < length) {
        auto p = reinterpret_cast<char*>(data + done);
        auto n = sending
#ifdef _WIN32
            ? send(s, p, static_cast<int>(length-done), 0)
#else
            ? send(s, p, length-done, MSG_NOSIGNAL)
#endif
            : recv(s, p, static_cast<int>(length-done), 0);
        if (n <= 0) return false;
        done += static_cast<std::size_t>(n);
    }
    return true;
}
bool write_frame(Socket s, Frame f) {
    auto h=encode(f);
    return h && transfer(s,h->data(),h->size(),true) &&
        transfer(s,f.payload.data(),f.payload.size(),true);
}
std::optional<Frame> read_frame(Socket s) {
    Header h{};
    if (!transfer(s,h.data(),h.size(),false)) return std::nullopt;
    auto f=decode(h);
    if (!f || !transfer(s,f->payload.data(),f->payload.size(),false))
        return std::nullopt;
    return f;
}
bool expect(Socket s,Type t,std::uint32_t seq,
            const std::vector<std::uint8_t>& payload={}) {
    auto f=read_frame(s);
    return f && matches(*f,t,seq,payload);
}
sockaddr_in address(std::uint16_t port,const char* ip) {
    sockaddr_in a{};
    a.sin_family=AF_INET;
    a.sin_port=htons(port);
    if (inet_pton(AF_INET,ip,&a.sin_addr)!=1)
        throw std::runtime_error("invalid numeric IPv4 address");
    auto host=ntohl(a.sin_addr.s_addr);
    if (!(host>>24==127 || host>>24==10 || host>>20==0xac1 ||
          host>>16==0xc0a8))
        throw std::runtime_error("only loopback and private LAN addresses allowed");
    return a;
}
std::uint16_t listen_at(Socket s,std::uint16_t port,const char* ip) {
    auto a=address(port,ip);
    if (bind(s,reinterpret_cast<sockaddr*>(&a),sizeof(a))!=0 || listen(s,1)!=0)
        throw std::runtime_error("listen failed");
    AddrLen size=sizeof(a);
    if (getsockname(s,reinterpret_cast<sockaddr*>(&a),&size)!=0)
        throw std::runtime_error("getsockname failed");
    return ntohs(a.sin_port);
}
bool serve(Socket listener) {
    // Limit idle waiting for an initial connection.
    fd_set readers;
    FD_ZERO(&readers);
    FD_SET(listener,&readers);
    timeval wait{60,0};
#ifdef _WIN32
    if (select(0,&readers,nullptr,nullptr,&wait)!=1) return false;
#else
    if (select(listener+1,&readers,nullptr,nullptr,&wait)!=1) return false;
#endif
    Handle peer(accept(listener,nullptr,nullptr));
    timeout(peer.value);
    auto s=peer.value;
    if (!expect(s,Type::hello,1) || !write_frame(s,{Type::welcome,1,{1,2}}))
        return false;
    bit::PlayerTrack guest(2);
    bit::GameplayAuthority gameplay;
    for (std::uint32_t seq=2;seq<=3602;++seq) {
        auto frame=read_frame(s);
        if (!frame) return false;
        if (matches(*frame,Type::leave,seq))
            return write_frame(s,{Type::bye,seq,{}});
        if (matches(*frame,Type::ping,seq)) {
            if (!write_frame(s,{Type::pong,seq,{}})) return false;
            continue;
        }
        if (frame->type!=Type::player_update || frame->sequence!=seq) return false;
        auto state=bit::decode_player(frame->payload);
        if (!state || state->tick!=seq || !guest.accept(*state)) return false;
        auto request_frame=read_frame(s);
        if (!request_frame || request_frame->type!=Type::gameplay_request ||
            request_frame->sequence!=seq) return false;
        auto request=bit::decode_gameplay_request(request_frame->payload);
        if (!request || request->tick!=seq || request->actor!=2) return false;
        if (!gameplay.apply(bit::synthetic_action(1,seq),1)) return false;
        auto result=gameplay.apply(*request,2);
        if (!result) return false;
        auto payload=bit::encode_player(bit::synthetic_player(1,seq));
        if (!payload || !write_frame(s,{Type::player_snapshot,seq,*payload})) return false;
        auto npcs=bit::encode_npcs(bit::synthetic_npcs(seq));
        if (!npcs || !write_frame(s,{Type::npc_snapshot,seq,*npcs})) return false;
        auto shared=bit::encode_gameplay(*result);
        if (!shared || !write_frame(s,{Type::gameplay_snapshot,seq,*shared})) return false;
        auto world=bit::encode_world(bit::synthetic_world(*result));
        if (!world || !write_frame(s,{Type::world_snapshot,seq,*world})) return false;
    }
    return false;
}
enum class Mode { normal, bad_header, bad_sequence, bad_player, bad_payload, bad_animation, unauthorized_npcs, unauthorized_gameplay, forged_actor, malformed_action, unauthorized_world, abrupt };
bool join_at(std::uint16_t port,const char* ip,unsigned count,Mode mode=Mode::normal,
             bool delay=false) {
    Handle peer(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
    timeout(peer.value);
    auto a=address(port,ip);
    if (connect(peer.value,reinterpret_cast<sockaddr*>(&a),sizeof(a))!=0)
        throw std::runtime_error("connect failed");
    auto s=peer.value;
    if (mode==Mode::bad_header) {
        Header h{};
        return transfer(s,h.data(),h.size(),true) && !read_frame(s);
    }
    if (!write_frame(s,{Type::hello,1,{}}) || !expect(s,Type::welcome,1,{1,2}))
        return false;
    if (mode==Mode::abrupt) return true;
    if (mode==Mode::bad_sequence)
        return write_frame(s,{Type::ping,3,{}}) && !read_frame(s);
    if (mode==Mode::unauthorized_npcs) {
        auto npcs=bit::encode_npcs(bit::synthetic_npcs(2));
        return npcs && write_frame(s,{Type::npc_snapshot,2,*npcs}) && !read_frame(s);
    }
    if (mode==Mode::bad_player || mode==Mode::bad_payload || mode==Mode::bad_animation) {
        auto payload=bit::encode_player(bit::synthetic_player(mode==Mode::bad_player?1:2,2));
        if (!payload) return false;
        if (mode==Mode::bad_payload) payload->pop_back();
        if (mode==Mode::bad_animation) (*payload)[43]=255;
        return write_frame(s,{Type::player_update,2,*payload}) && !read_frame(s);
    }
    if (mode==Mode::unauthorized_world) {
        return write_frame(s,{Type::world_snapshot,2,{}}) && !read_frame(s);
    }
    if (mode==Mode::unauthorized_gameplay) {
        return write_frame(s,{Type::gameplay_snapshot,2,{}}) && !read_frame(s);
    }
    if (mode==Mode::forged_actor || mode==Mode::malformed_action) {
        auto p=bit::encode_player(bit::synthetic_player(2,2));
        auto r=bit::encode_gameplay_request(bit::synthetic_action(
            mode==Mode::forged_actor?1:2,2));
        if (!p || !r) return false;
        if (mode==Mode::malformed_action) (*r)[11]=255;
        return write_frame(s,{Type::player_update,2,*p}) &&
            write_frame(s,{Type::gameplay_request,2,*r}) && !read_frame(s);
    }
    bit::PlayerTrack host(1);
    bit::GameplayAuthority reference; // loopback fixture comparison only
    std::uint32_t last_gameplay_tick=0;
    bit::NpcRegistry npcs;
    bit::WorldRegistry world;
    for (std::uint32_t seq=2;seq<count+2;++seq) {
        auto payload=bit::encode_player(bit::synthetic_player(2,seq));
        if (!payload || !write_frame(s,{Type::player_update,seq,*payload})) return false;
        auto request=bit::synthetic_action(2,seq);
        auto action=bit::encode_gameplay_request(request);
        if (!action || !write_frame(s,{Type::gameplay_request,seq,*action})) return false;
        auto frame=read_frame(s);
        if (!frame || frame->type!=Type::player_snapshot || frame->sequence!=seq) return false;
        auto state=bit::decode_player(frame->payload);
        if (!state || state->tick!=seq || !host.accept(*state)) return false;
        auto npc_frame=read_frame(s);
        if (!npc_frame || npc_frame->type!=Type::npc_snapshot || npc_frame->sequence!=seq)
            return false;
        auto snapshot=bit::decode_npcs(npc_frame->payload);
        if (!snapshot || snapshot->tick!=seq) return false;
        auto delta=npcs.apply(*snapshot);
        if (!delta || npcs.size()!=snapshot->actors.size()) return false;
        if (mode==Mode::normal && !delay && *snapshot!=bit::synthetic_npcs(seq)) return false;
        auto shared_frame=read_frame(s);
        if (!shared_frame || shared_frame->type!=Type::gameplay_snapshot ||
            shared_frame->sequence!=seq) return false;
        auto shared=bit::decode_gameplay(shared_frame->payload);
        if (!shared || shared->tick!=seq || shared->tick<=last_gameplay_tick ||
            shared->target!=request.target) return false;
        last_gameplay_tick=shared->tick;
        if (!delay) {
            if (!reference.apply(bit::synthetic_action(1,seq),1)) return false;
            auto expected=reference.apply(request,2);
            if (!expected || *expected!=*shared) return false;
        }
        auto world_frame=read_frame(s);
        if (!world_frame || world_frame->type!=Type::world_snapshot ||
            world_frame->sequence!=seq) return false;
        auto world_state=bit::decode_world(world_frame->payload);
        if (!world_state || world_state->tick!=seq) return false;
        auto changes=world.apply(*world_state,*shared);
        if (!changes || world.size()!=world_state->objects.size()) return false;
        if (!delay && *world_state!=bit::synthetic_world(*shared)) return false;
        auto display=host.sample(0.5f);
        auto blend=host.animation_blend(0.5f);
        if (!display || !blend) return false;
        if (delay) {
            std::cout << "SYNTHETIC host ID " << display->id << " position "
                      << display->position[0] << "," << display->position[1]
                      << "," << display->position[2]
                      << " model " << display->appearance.model
                      << " variant " << display->appearance.variant
                      << " body yaw " << display->body_yaw
                      << " motion " << bit::motion_name(blend->from.motion)
                      << " -> " << bit::motion_name(blend->to.motion)
                      << " weight " << blend->weight << std::endl;
            std::cout << "SYNTHETIC NPCs " << npcs.size()
                      << " spawn " << delta->spawned.size()
                      << " despawn " << delta->despawned.size()
                      << " update " << delta->updated.size() << std::endl;
            for (const auto& actor:snapshot->actors) {
                auto p=npcs.sample(actor.id,0.5f);
                if (!p) return false;
                std::cout << "  NPC " << p->id << ":" << p->generation
                          << " position " << p->position[0] << "," << p->position[1]
                          << "," << p->position[2] << " " << bit::motion_name(p->animation.motion)
                          << std::endl;
            }
            std::cout << "SYNTHETIC gameplay switch " << shared->shared_switch
                      << " result " << static_cast<unsigned>(shared->outcome)
                      << " inventories " << shared->inventory_count[0]
                      << "/" << shared->inventory_count[1]
                      << " interactions " << shared->interaction_count[0]
                      << "/" << shared->interaction_count[1] << std::endl;
            auto door=world.find(210);
            auto container=world.find(211);
            if (!door || !container) return false;
            std::cout << "SYNTHETIC world objects " << world.size()
                      << " spawn " << changes->spawned.size()
                      << " despawn " << changes->despawned.size()
                      << " update " << changes->updated.size()
                      << " door " << door->state
                      << " container " << container->state << std::endl;
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
    return write_frame(s,{Type::leave,count+2,{}}) &&
        expect(s,Type::bye,count+2);
}
bool test_case(Mode mode) {
    Handle listener(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
    auto port=listen_at(listener.value,0,"127.0.0.1");
    bool client_ok=false, client_error=false;
    std::thread client([&]{
        try { client_ok=join_at(port,"127.0.0.1",8,mode); }
        catch (...) { client_error=true; }
    });
    bool server_ok=false, server_error=false;
    try { server_ok=serve(listener.value); }
    catch (...) { server_error=true; }
    client.join();
    return !client_error && !server_error && client_ok &&
        server_ok==(mode==Mode::normal);
}
unsigned number(std::string_view input,unsigned max) {
    unsigned value=0;
    auto [end,error]=std::from_chars(input.data(),input.data()+input.size(),value);
    if (error!=std::errc{} || end!=input.data()+input.size() || !value || value>max)
        throw std::runtime_error("invalid numeric argument");
    return value;
}
int main(int argc,char** argv) {
    try {
        Network network;
        if (argc==2 && std::string_view(argv[1])=="selftest") {
            for (auto mode:{Mode::normal,Mode::bad_header,Mode::bad_sequence,Mode::bad_player,Mode::bad_payload,Mode::bad_animation,Mode::unauthorized_npcs,Mode::unauthorized_gameplay,Mode::forged_actor,Mode::malformed_action,Mode::unauthorized_world,Mode::abrupt})
                if (!test_case(mode)) return 1;
            std::cout << "Session and synthetic player/NPC/gameplay/world exchange tests passed\n";
            return 0;
        }
        if (argc<3 || argc>5) {
            std::cerr << "BIT 0.9.0: host PORT [BIND_IP] | join PORT [HOST_IP] [SECONDS] | selftest\n";
            return 2;
        }
        auto port=static_cast<std::uint16_t>(number(argv[2],65535));
        auto ip=argc>=4?argv[3]:"127.0.0.1";
        bool ok=false;
        if (std::string_view(argv[1])=="host" && argc<=4) {
            Handle listener(socket(AF_INET,SOCK_STREAM,IPPROTO_TCP));
            std::cout << "Listening on " << ip << ":" << listen_at(listener.value,port,ip) << std::endl;
            ok=serve(listener.value);
        } else if (std::string_view(argv[1])=="join") {
            auto count=argc==5?number(argv[4],3600):10;
            ok=join_at(port,ip,count,Mode::normal,true);
        } else return 2;
        std::cout << (ok?"Session closed normally\n":"Session failed or disconnected\n");
        return ok?0:1;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
