// net_tcp.h — POSIX-частина кодека каналу (ДЗ 10): TCP-кадр і пошук адреси.
//
// Цей файл НАДАНО. Його не потрібно змінювати: він задає той самий формат
// TCP-кадру, яким наданий сервер надсилає сценарії.
//
// TCP-кадр: 4 байти довжини (мережевий порядок, big-endian) + payload.

#ifndef NET_TCP_H
#define NET_TCP_H

#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>

namespace net_tcp {

// Поле довжини приходить із мережі — його перевіряють до виділення пам'яті.
inline constexpr std::uint32_t kMaxFrame = 64u * 1024u;
inline constexpr std::size_t kHeaderSize = 4;

inline void put_u32_be(std::uint8_t* out, std::uint32_t v) {
    out[0] = static_cast<std::uint8_t>((v >> 24) & 0xFFu);
    out[1] = static_cast<std::uint8_t>((v >> 16) & 0xFFu);
    out[2] = static_cast<std::uint8_t>((v >> 8) & 0xFFu);
    out[3] = static_cast<std::uint8_t>(v & 0xFFu);
}

inline std::uint32_t get_u32_be(const std::uint8_t* in) {
    return (static_cast<std::uint32_t>(in[0]) << 24) |
           (static_cast<std::uint32_t>(in[1]) << 16) |
           (static_cast<std::uint32_t>(in[2]) << 8) |
            static_cast<std::uint32_t>(in[3]);
}

// Кадр цілком: заголовок + вміст.
inline std::string encode_frame(const std::string& payload) {
    std::uint8_t header[kHeaderSize];
    put_u32_be(header, static_cast<std::uint32_t>(payload.size()));
    return std::string(reinterpret_cast<const char*>(header), kHeaderSize) + payload;
}

// send() може записати менше, ніж передано, тому — цикл до повного надсилання.
inline bool send_all(int fd, const std::string& data) {
    std::size_t sent = 0;
    while (sent < data.size()) {
        const ssize_t n = ::send(fd, data.data() + sent, data.size() - sent, 0);
        if (n <= 0) return false;
        sent += static_cast<std::size_t>(n);
    }
    return true;
}

inline bool send_frame(int fd, const std::string& payload) {
    return send_all(fd, encode_frame(payload));
}

// Шукає IPv4-адресу вузла за іменем ("server", "proxy", "127.0.0.1").
// У мережі docker compose ім'я сервісу може ще не резолвитися в перші секунди
// після запуску — тоді функція повертає false, і виклик варто повторити.
inline bool resolve_ipv4(const std::string& host, int port, sockaddr_in& out) {
    addrinfo hints{};
    hints.ai_family = AF_INET;
    addrinfo* res = nullptr;
    const std::string port_text = std::to_string(port);
    if (::getaddrinfo(host.c_str(), port_text.c_str(), &hints, &res) != 0 || res == nullptr) {
        return false;
    }
    std::memcpy(&out, res->ai_addr, sizeof(sockaddr_in));
    ::freeaddrinfo(res);
    return true;
}

}  // namespace net_tcp

#endif  // NET_TCP_H
