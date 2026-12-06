#include <array>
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

using Packet = std::array<char, 8>;
constexpr Packet hello{'B','I','T','1',1,0,0,0};
constexpr Packet welcome{'B','I','T','1',2,0,0,0};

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

bool transfer(Socket s, Packet& p, bool sending) {
    std::size_t done = 0;
    while (done < p.size()) {
        auto n = sending
#ifdef _WIN32
            ? send(s, p.data() + done, static_cast<int>(p.size()-done), 0)
#else
            ? send(s, p.data() + done, p.size()-done, MSG_NOSIGNAL)
#endif
            : recv(s, p.data() + done, static_cast<int>(p.size()-done), 0);
        if (n <= 0) return false;
        done += static_cast<std::size_t>(n);
    }
    return true;
}

sockaddr_in address(std::uint16_t port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return a;
}

std::uint16_t listen_local(Socket s, std::uint16_t port) {
    auto a = address(port);
    if (bind(s, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0 ||
        listen(s, 1) != 0)
        throw std::runtime_error("listen failed");
    AddrLen size = sizeof(a);
    if (getsockname(s, reinterpret_cast<sockaddr*>(&a), &size) != 0)
        throw std::runtime_error("getsockname failed");
    return ntohs(a.sin_port);
}

bool serve(Socket listener) {
    Handle peer(accept(listener, nullptr, nullptr));
    timeout(peer.value);
    Packet p{};
    if (!transfer(peer.value, p, false) || p != hello) return false;
    p = welcome;
    return transfer(peer.value, p, true);
}

bool connect_local(std::uint16_t port, bool valid = true) {
    Handle peer(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    timeout(peer.value);
    auto a = address(port);
    if (connect(peer.value, reinterpret_cast<sockaddr*>(&a), sizeof(a)) != 0)
        throw std::runtime_error("connect failed");
    Packet p = hello;
    if (!valid) p[0] = 'X';
    return transfer(peer.value, p, true) &&
           transfer(peer.value, p, false) && p == welcome;
}

bool test_case(bool valid) {
    Handle listener(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
    auto port = listen_local(listener.value, 0);
    bool client_ok = false;
    bool client_error = false;
    // Connect and queue a request before accepting. Backlog is one.
    std::thread client([&] {
        try { client_ok = connect_local(port, valid); }
        catch (...) { client_error = true; }
    });
    bool server_ok = false;
    bool server_error = false;
    try { server_ok = serve(listener.value); }
    catch (...) { server_error = true; }
    client.join();
    return !client_error && !server_error &&
           client_ok == valid && server_ok == valid;
}

int main(int argc, char** argv) {
    try {
        Network network;
        if (argc == 2 && std::string_view(argv[1]) == "selftest") {
            if (!test_case(true) || !test_case(false)) return 1;
            std::cout << "BIT handshake and invalid-message rejection passed\n";
            return 0;
        }
        if (argc != 3) {
            std::cerr << "BIT 0.2.0: host PORT | join PORT | selftest\n";
            return 2;
        }
        std::string_view input(argv[2]);
        unsigned port = 0;
        auto [end, error] = std::from_chars(input.data(), input.data()+input.size(), port);
        if (error != std::errc{} || end != input.data()+input.size() ||
            port == 0 || port > 65535) return 2;
        bool ok = false;
        if (std::string_view(argv[1]) == "host") {
            Handle listener(socket(AF_INET, SOCK_STREAM, IPPROTO_TCP));
            std::cout << "Listening on 127.0.0.1:"
                      << listen_local(listener.value, static_cast<std::uint16_t>(port))
                      << std::endl;
            ok = serve(listener.value);
        } else if (std::string_view(argv[1]) == "join") {
            ok = connect_local(static_cast<std::uint16_t>(port));
        } else return 2;
        std::cout << (ok ? "Handshake accepted\n" : "Handshake rejected\n");
        return ok ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
