#include "udp_endpoint.h"
#include "net_codec.h"
#include <arpa/inet.h>
#include <cerrno>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdexcept>
#include <system_error>
#include <unistd.h>
#include <algorithm>
#include <array>

UdpEndpoint::UdpEndpoint(std::uint16_t port) {
    socket_fd_ = ::socket(AF_INET, SOCK_DGRAM, 0);

    if (socket_fd_ < 0) {
        throw std::system_error(errno, std::generic_category(), "не вдалося створити UDP-сокет");
    }

    const auto fail = [this](int error, const char* operation) {
        ::close(socket_fd_);
        socket_fd_ = -1;
        throw std::system_error(error, std::generic_category(), operation);
    };

    const int flags = ::fcntl(socket_fd_, F_GETFL, 0);
    if (flags < 0) {
        fail(errno, "не вдалося отримати прапорці UDP-сокета");
    }

    if (::fcntl(socket_fd_, F_SETFL, flags | O_NONBLOCK) < 0) {
        fail(errno, "не вдалося ввімкнути неблокувальний режим UDP-сокета");
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = htonl(INADDR_ANY);
    address.sin_port = htons(port);

    if (::bind(socket_fd_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        fail(errno, "не вдалося прив'язати UDP-сокет");
    }
}

UdpEndpoint::~UdpEndpoint() {

    if (socket_fd_ >= 0) {
        ::close(socket_fd_);
    }
}

std::optional<ReceivedDatagram> UdpEndpoint::receive() {
    std::array<char, net_codec::kMaxDatagram + 1> buffer{};
    ReceivedDatagram datagram;
    datagram.sender_length = sizeof(datagram.sender);

    const ssize_t received = ::recvfrom(
        socket_fd_, buffer.data(), buffer.size(), MSG_TRUNC,
        reinterpret_cast<sockaddr*>(&datagram.sender), &datagram.sender_length);

    if (received < 0) {
        if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
            return std::nullopt;
        }
        throw std::system_error(errno, std::generic_category(), "не вдалося отримати UDP-датаграму");
    }

    const auto copied = std::min<std::size_t>(
        static_cast<std::size_t>(received), buffer.size());

    datagram.data.assign(buffer.data(), copied);
    return datagram;
}

void UdpEndpoint::send_to(
    const std::string& data, const ReceivedDatagram& destination) const {

    if (data.size() > net_codec::kMaxDatagram) {
        throw std::length_error("Розмір UDP-датаграми перевищує межу протоколу.");
    }

    const ssize_t sent = ::sendto(
        socket_fd_, data.data(), data.size(), 0,
        reinterpret_cast<const sockaddr*>(&destination.sender),
        destination.sender_length);

    if (sent < 0) {
        throw std::system_error(errno, std::generic_category(), "не вдалося надіслати UDP-датаграму");
    }

    if (static_cast<std::size_t>(sent) != data.size()) {
        throw std::runtime_error("Надіслано неповну UDP-датаграму.");
    }
}