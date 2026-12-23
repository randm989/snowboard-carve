// Real packets on a real socket, for test_together to run separate programs with. Linux and macOS only;
// Unreal has its own (NearbyLink.h). An address is the IP and the port, in one number.
#pragma once
#include "../core/Wire.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <unistd.h>

class UdpLink : public board::Link {
public:
    double loss = 0;  // share of what is sent that is thrown away
    explicit UdpLink(int port) : socket_(::socket(AF_INET, SOCK_DGRAM, 0)) {
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(uint16_t(port));
        a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        good = ::bind(socket_, reinterpret_cast<sockaddr*>(&a), sizeof a) == 0;
        ::fcntl(socket_, F_SETFL, O_NONBLOCK);
    }
    ~UdpLink() override { ::close(socket_); }
    static uint64_t local(int port) { return uint64_t(INADDR_LOOPBACK) << 16 | uint64_t(port); }
    void send(uint64_t to, const board::Bytes& b) override {
        if (double(luck_ = luck_ * 1664525u + 1013904223u) / 4294967296.0 < loss) return;
        sockaddr_in a{};
        a.sin_family = AF_INET;
        a.sin_port = htons(uint16_t(to & 0xffff));
        a.sin_addr.s_addr = htonl(uint32_t(to >> 16));
        ::sendto(socket_, b.data(), b.size(), 0, reinterpret_cast<sockaddr*>(&a), sizeof a);
    }
    bool receive(uint64_t& from, board::Bytes& b) override {
        b.resize(2048);
        sockaddr_in a{};
        socklen_t n = sizeof a;
        const ssize_t got = ::recvfrom(socket_, b.data(), b.size(), 0, reinterpret_cast<sockaddr*>(&a), &n);
        if (got <= 0) return false;
        b.resize(size_t(got));
        from = uint64_t(ntohl(a.sin_addr.s_addr)) << 16 | ntohs(a.sin_port);
        return true;
    }
    bool good = false;

private:
    int socket_;
    uint32_t luck_ = 7;
};
