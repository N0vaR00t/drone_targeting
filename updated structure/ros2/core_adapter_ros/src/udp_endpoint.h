#ifndef CORE_ADAPTER_ROS_UDP_ENDPOINT_H
#define CORE_ADAPTER_ROS_UDP_ENDPOINT_H

#include <cstdint>
#include <optional>
#include <string>
#include <sys/socket.h>

struct ReceivedDatagram {
    std::string data;
    sockaddr_storage sender{};
    socklen_t sender_length = 0;
};

class UdpEndpoint {
    
public:
    explicit UdpEndpoint(std::uint16_t port);
    ~UdpEndpoint();

    UdpEndpoint(const UdpEndpoint&) = delete;
    UdpEndpoint& operator=(const UdpEndpoint&) = delete;

    std::optional<ReceivedDatagram> receive();
    void send_to(const std::string& data, const ReceivedDatagram& destination) const;

private:
    int socket_fd_ = -1;
};

#endif