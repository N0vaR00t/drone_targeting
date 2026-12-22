#include "adapter.h"
#include "net_codec.h"
#include "net_tcp.h"
#include <arpa/inet.h>
#include <fcntl.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <iostream>
#include <string>
#include <utility>

namespace {

using Clock = std::chrono::steady_clock;

struct Config {

    std::string server_host = "127.0.0.1";
    int server_port = 7000;
    int udp_port = 9000;
};

class Socket {

public:
    explicit Socket(int fd = -1) : fd_(fd) {}
    ~Socket() { reset(); }
    int get() const { return fd_; }
    bool valid() const { return fd_ >= 0; }
    void reset(int fd = -1) {
        if (fd_ >= 0) ::close(fd_);
        fd_ = fd;
    }

private:
    int fd_;
};

bool parse_port(const char* text, int& port) {

    char* end = nullptr;
    const long value = std::strtol(text, &end, 10);
    if (end == text || *end != '\0' || value < 1 || value > 65535) return false;
    port = static_cast<int>(value);
    return true;
}

bool parse_args(int argc, char** argv, Config& config) {

    for (int i = 1; i < argc; ++i) {
        if (i + 1 >= argc) return false;
        const std::string option = argv[i];
        const char* value = argv[++i];
        if (option == "--server-host") config.server_host = value;
        else if (option == "--server-port") {
            if (!parse_port(value, config.server_port)) return false;
        } else if (option == "--udp-port") {
            if (!parse_port(value, config.udp_port)) return false;
        } else if (option == "--history") {
            int capacity = 0;
            if (!parse_port(value, capacity) || capacity != 16) return false;
        } else return false;
    }
    return !config.server_host.empty();
}

int make_udp_socket(int port) {

    const int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) return -1;
    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(static_cast<std::uint16_t>(port));
    if (::bind(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        ::close(fd);
        return -1;
    }
    return fd;
}

int connect_to_server(const Config& config, bool& connecting) {

    connecting = false;
    sockaddr_in address{};
    if (!net_tcp::resolve_ipv4(config.server_host, config.server_port, address)) return -1;
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    const int flags = ::fcntl(fd, F_GETFL, 0);
    if (flags < 0 || ::fcntl(fd, F_SETFL, flags | O_NONBLOCK) < 0) {
        ::close(fd);
        return -1;
    }
    if (::connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        if (errno == EINPROGRESS) {
            connecting = true;
            return fd;
        }
        ::close(fd);
        return -1;
    }
    return fd;
}

class Adapter {

public:
    explicit Adapter(Config config)
        : config_(std::move(config)), udp_(make_udp_socket(config_.udp_port)) {}
    int run();

private:
    void on_udp_readable();
    void on_tcp_readable();

    Config config_;
    Socket udp_;
    Socket tcp_;
    bool tcp_connecting_ = false;
    Clock::time_point next_connect{};
    std::string tcp_buffer_;
    History history_;
};

void Adapter::on_tcp_readable() {
    char chunk[4096];
    const ssize_t n = ::recv(tcp_.get(), chunk, sizeof(chunk), 0);
    if (n <= 0) {
        tcp_.reset();
        tcp_connecting_ = false;
        tcp_buffer_.clear();
        next_connect = Clock::now() + std::chrono::seconds(1);
        return;
    }
    tcp_buffer_.append(chunk, static_cast<std::size_t>(n));

    while (tcp_buffer_.size() >= net_tcp::kHeaderSize) {
        const auto* header = reinterpret_cast<const std::uint8_t*>(tcp_buffer_.data());
        const std::uint32_t len = net_tcp::get_u32_be(header);
        if (len > net_tcp::kMaxFrame) {
            tcp_.reset();
            tcp_connecting_ = false;
            tcp_buffer_.clear();
            next_connect = Clock::now() + std::chrono::seconds(1);
            return;
        }
        if (tcp_buffer_.size() < net_tcp::kHeaderSize + len) {
            return;  
        }

        const std::string frame = tcp_buffer_.substr(net_tcp::kHeaderSize, len);
        tcp_buffer_.erase(0, net_tcp::kHeaderSize + len);

        std::string error;
        std::optional<Record> record = make_record(frame, error);
        if (record) history_.add(std::move(*record));
        else std::cerr << "adapter: rejected scenario: " << error << '\n';
    }
}

void Adapter::on_udp_readable() {

    char raw[net_codec::kMaxDatagram + 1];
    sockaddr_in peer{};
    socklen_t peer_size = sizeof(peer);
    const ssize_t n = ::recvfrom(udp_.get(), raw, sizeof(raw), 0,
                                 reinterpret_cast<sockaddr*>(&peer), &peer_size);
    if (n <= 0 || static_cast<std::size_t>(n) > net_codec::kMaxDatagram) return;

    std::string request;
    if (!net_codec::decode_datagram(std::string(raw, static_cast<std::size_t>(n)), request)) return;
    for (const std::string& response : handle_request(request, history_)) {
        const std::string datagram = net_codec::encode_datagram(response);
        if (::sendto(udp_.get(), datagram.data(), datagram.size(), 0,
                     reinterpret_cast<const sockaddr*>(&peer), peer_size) < 0) {
            std::perror("adapter: sendto");
        }
    }
}

int Adapter::run() {

    if (!udp_.valid()) {
        std::perror("adapter: UDP bind");
        return 1;
    }

for (;;) {

    if (tcp_connecting_ && Clock::now() >= next_connect) {
        tcp_.reset();
        tcp_connecting_ = false;
    }
    if (!tcp_.valid() && Clock::now() >= next_connect) {
        tcp_.reset(connect_to_server(config_, tcp_connecting_));
        next_connect = Clock::now() + std::chrono::seconds(1);
    }

    fd_set set, write_set;
    FD_ZERO(&set);
    FD_ZERO(&write_set);
    FD_SET(udp_.get(), &set);
    if (tcp_.valid()) {
        if (tcp_connecting_) FD_SET(tcp_.get(), &write_set);
        else FD_SET(tcp_.get(), &set);
    }

    timeval tv{0, 200000};

    if (::select(std::max(udp_.get(), tcp_.get()) + 1, &set, &write_set, nullptr, &tv) <= 0) {
        continue;
    }
    if (FD_ISSET(udp_.get(), &set)) on_udp_readable();
    if (tcp_.valid() && tcp_connecting_ && FD_ISSET(tcp_.get(), &write_set)) {
        int error = 0;
        socklen_t size = sizeof(error);
        if (::getsockopt(tcp_.get(), SOL_SOCKET, SO_ERROR, &error, &size) < 0 || error != 0) {
            if (error != 0) errno = error;
            std::perror("adapter: connect");
            tcp_.reset();
            tcp_connecting_ = false;
        } else {
            tcp_connecting_ = false;
        }
    }
    if (tcp_.valid() && !tcp_connecting_ && FD_ISSET(tcp_.get(), &set)) on_tcp_readable();
}
}

}  

int main(int argc, char** argv) {
    
    std::signal(SIGPIPE, SIG_IGN);
    Config config;
    if (!parse_args(argc, argv, config)) {
        std::cerr << "Usage: core_adapter [--server-host host] [--server-port port] "
                     "[--udp-port port] [--history 16]\n";
        return 2;
    }
    return Adapter(std::move(config)).run();
}
