// net_codec.h — переносна частина кодека каналу (ДЗ 10, ДЗ 12).
//
// Цей файл НАДАНО. Його не потрібно змінювати: він задає формат датаграм,
// який використовують наданий клієнт, проксі та адаптер ядра. Залежить лише від
// стандартної бібліотеки, тому підходить і для POSIX-коду, і для Qt (ДЗ 12).
//
// UDP-датаграма: <payload>|<CRC4HEX>
//   CRC-16/CCITT-FALSE над байтами <payload>, чотири шістнадцяткові цифри.
//
// Усе, що стосується надійності (історія, номери частин, повтори, тайм-аути),
// тут навмисно відсутнє — це частина завдання.

#ifndef NET_CODEC_H
#define NET_CODEC_H

#include <cstddef>
#include <cstdint>
#include <string>

namespace net_codec {

// Максимальний розмір датаграми, яку надсилають вузли системи.
inline constexpr std::size_t kMaxDatagram = 1400;

// --- CRC-16/CCITT-FALSE: поліном 0x1021, початкове значення 0xFFFF ---------
inline std::uint16_t crc16(const void* data, std::size_t n) {
    const auto* bytes = static_cast<const std::uint8_t*>(data);
    std::uint16_t crc = 0xFFFFu;
    for (std::size_t i = 0; i < n; ++i) {
        crc = static_cast<std::uint16_t>(crc ^ (static_cast<std::uint16_t>(bytes[i]) << 8));
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc & 0x8000u) ? static_cast<std::uint16_t>((crc << 1) ^ 0x1021u)
                                  : static_cast<std::uint16_t>(crc << 1);
        }
    }
    return crc;
}

inline std::uint16_t crc16(const std::string& s) { return crc16(s.data(), s.size()); }

// --- <payload>|<CRC4HEX> ------------------------------------------------------
inline std::string encode_datagram(const std::string& payload) {
    static const char* kHex = "0123456789ABCDEF";
    const std::uint16_t crc = crc16(payload);
    std::string out = payload;
    out += '|';
    out += kHex[(crc >> 12) & 0xFu];
    out += kHex[(crc >> 8) & 0xFu];
    out += kHex[(crc >> 4) & 0xFu];
    out += kHex[crc & 0xFu];
    return out;
}

// Повертає false, якщо датаграма пошкоджена (немає роздільника, некоректна
// шістнадцяткова сума або сума не збігається з умістом). Лише при true
// у payload записується вміст.
inline bool decode_datagram(const std::string& raw, std::string& payload) {
    if (raw.size() < 5) return false;
    const std::size_t bar = raw.rfind('|');
    if (bar == std::string::npos || raw.size() - bar != 5) return false;

    std::uint16_t got = 0;
    for (std::size_t i = bar + 1; i < raw.size(); ++i) {
        const char c = raw[i];
        int digit;
        if (c >= '0' && c <= '9')      digit = c - '0';
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
        else                           return false;
        got = static_cast<std::uint16_t>((got << 4) | static_cast<std::uint16_t>(digit));
    }

    std::string body = raw.substr(0, bar);
    if (crc16(body) != got) return false;
    payload = std::move(body);
    return true;
}

}  // namespace net_codec

#endif  // NET_CODEC_H
