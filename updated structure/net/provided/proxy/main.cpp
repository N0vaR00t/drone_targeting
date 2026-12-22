// proxy — посередник, який навмисно псує UDP-канал: відкидає, затримує,
// переставляє, дублює й пошкоджує датаграми в обох напрямках. Потрібен, щоб
// нестабільність зв'язку була відтворюваною, а не випадковою.
//
// Цей вузол НАДАНО і не потребує змін.
//
// Клієнт (земля) надсилає датаграми на --listen; проксі пересилає їх на
// --upstream (адаптер ядра), а відповіді — останньому клієнту, від якого щось
// надходило. Адресу --upstream проксі уточнює кожні 2 с, тож перезапуск
// контейнера адаптера ядра не потребує перезапуску проксі.
//
//   proxy [--listen 9500] [--upstream adapter:9000]
//         [--drop 0.25] [--dup 0.05] [--corrupt 0.05]
//         [--delay-ms 250] [--seed 42]
//
// --drop      частка датаграм, які зникають безслідно
// --dup       частка датаграм, які доставляються двічі
// --corrupt   частка датаграм, у яких інвертується один випадковий біт
//             (доходять, але не проходять перевірку CRC)
// --delay-ms  максимальна затримка; фактична — рівномірно з [0, delay-ms],
//             через що порядок доставки перестає збігатися з порядком
//             надсилання
// --seed      зерно генератора: той самий seed дає ту саму послідовність збоїв

#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <random>
#include <string>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;

struct Pending {
    Clock::time_point due;
    std::string       data;
    bool              to_upstream = false;
};

struct Args {
    int         listen_port = 9500;
    std::string upstream    = "adapter:9000";
    double      drop        = 0.25;
    double      dup         = 0.05;
    double      corrupt     = 0.05;
    int         delay_ms    = 250;
    unsigned    seed        = 42;
};

Args parse_args(int argc, char** argv) {
    Args a;
    for (int i = 1; i < argc; ++i) {
        const std::string opt = argv[i];
        if (opt == "--listen" && i + 1 < argc)        a.listen_port = std::atoi(argv[++i]);
        else if (opt == "--upstream" && i + 1 < argc) a.upstream = argv[++i];
        else if (opt == "--drop" && i + 1 < argc)     a.drop = std::atof(argv[++i]);
        else if (opt == "--dup" && i + 1 < argc)      a.dup = std::atof(argv[++i]);
        else if (opt == "--corrupt" && i + 1 < argc)  a.corrupt = std::atof(argv[++i]);
        else if (opt == "--delay-ms" && i + 1 < argc) a.delay_ms = std::atoi(argv[++i]);
        else if (opt == "--seed" && i + 1 < argc)
            a.seed = static_cast<unsigned>(std::atoi(argv[++i]));
    }
    return a;
}

bool resolve(const std::string& hostport, sockaddr_in& out) {
    const std::size_t colon = hostport.rfind(':');
    if (colon == std::string::npos) return false;
    const std::string host = hostport.substr(0, colon);
    const std::string port = hostport.substr(colon + 1);

    addrinfo hints{};
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_DGRAM;

    addrinfo* res = nullptr;
    if (::getaddrinfo(host.c_str(), port.c_str(), &hints, &res) != 0 || res == nullptr) {
        return false;
    }
    std::memcpy(&out, res->ai_addr, sizeof(sockaddr_in));
    ::freeaddrinfo(res);
    return true;
}

}  // namespace

int main(int argc, char** argv) {
    const Args args = parse_args(argc, argv);

    sockaddr_in upstream{};
    // Ім'я вузла в мережі docker може ще не резолвитися в перші секунди.
    for (int attempt = 0; !resolve(args.upstream, upstream); ++attempt) {
        if (attempt >= 30) {
            std::cerr << "proxy: не вдалося визначити адресу " << args.upstream << '\n';
            return 1;
        }
        ::usleep(500000);
    }

    const int down_fd = ::socket(AF_INET, SOCK_DGRAM, 0);   // до клієнта (земля)
    const int up_fd   = ::socket(AF_INET, SOCK_DGRAM, 0);   // до адаптера ядра
    if (down_fd < 0 || up_fd < 0) { std::perror("socket"); return 1; }

    sockaddr_in local{};
    local.sin_family      = AF_INET;
    local.sin_addr.s_addr = htonl(INADDR_ANY);
    local.sin_port        = htons(static_cast<uint16_t>(args.listen_port));
    if (::bind(down_fd, reinterpret_cast<sockaddr*>(&local), sizeof(local)) < 0) {
        std::perror("bind");
        return 1;
    }

    std::cerr << "proxy: 0.0.0.0:" << args.listen_port << " ⇄ " << args.upstream
              << "  drop=" << args.drop << " dup=" << args.dup
              << " corrupt=" << args.corrupt << " delay≤" << args.delay_ms
              << "мс seed=" << args.seed << '\n';

    std::mt19937                           rng(args.seed);
    std::uniform_real_distribution<double> chance(0.0, 1.0);
    std::uniform_int_distribution<int>     delay(0, std::max(0, args.delay_ms));
    std::uniform_int_distribution<int>     bit(0, 7);

    std::vector<Pending> queue;
    sockaddr_in          client{};
    socklen_t            client_len = 0;

    long dropped = 0, duplicated = 0, corrupted = 0, forwarded = 0;

    for (;;) {
        // Найближчий момент, коли треба відправити відкладену датаграму.
        Clock::time_point now = Clock::now();
        Clock::time_point next = now + std::chrono::milliseconds(100);
        for (const Pending& p : queue) next = std::min(next, p.due);

        timeval tv{};
        const auto wait_us = std::chrono::duration_cast<std::chrono::microseconds>(
                                 std::max(next - now, Clock::duration::zero()))
                                 .count();
        tv.tv_sec  = static_cast<time_t>(wait_us / 1000000);
        tv.tv_usec = static_cast<suseconds_t>(wait_us % 1000000);

        fd_set set;
        FD_ZERO(&set);
        FD_SET(down_fd, &set);
        FD_SET(up_fd, &set);

        const int ready = ::select(std::max(down_fd, up_fd) + 1, &set, nullptr, nullptr, &tv);

        if (ready > 0) {
            for (int fd : {down_fd, up_fd}) {
                if (!FD_ISSET(fd, &set)) continue;

                char        buf[2048];
                sockaddr_in from{};
                socklen_t   from_len = sizeof(from);
                const ssize_t n = ::recvfrom(fd, buf, sizeof(buf), 0,
                                             reinterpret_cast<sockaddr*>(&from), &from_len);
                if (n <= 0) continue;

                const bool to_upstream = (fd == down_fd);
                if (to_upstream) {                 // запам'ятовуємо, кому відповідати
                    client     = from;
                    client_len = from_len;
                }

                std::string data(buf, static_cast<std::size_t>(n));
                if (chance(rng) < args.drop) {
                    ++dropped;
                    continue;
                }

                if (!data.empty() && chance(rng) < args.corrupt) {
                    // Інвертуємо один біт: датаграма дійде, але не пройде CRC.
                    std::uniform_int_distribution<std::size_t> pos(0, data.size() - 1);
                    const std::size_t i = pos(rng);
                    data[i] = static_cast<char>(data[i] ^ (1 << bit(rng)));
                    ++corrupted;
                }

                const int copies = (chance(rng) < args.dup) ? 2 : 1;
                if (copies == 2) ++duplicated;
                for (int c = 0; c < copies; ++c) {
                    queue.push_back(Pending{
                        Clock::now() + std::chrono::milliseconds(delay(rng)), data, to_upstream});
                }
            }
        }

        // Відправляємо все, чий час настав.
        now = Clock::now();
        std::vector<Pending> still_waiting;
        still_waiting.reserve(queue.size());
        for (Pending& p : queue) {
            if (p.due > now) {
                still_waiting.push_back(std::move(p));
                continue;
            }
            if (p.to_upstream) {
                ::sendto(up_fd, p.data.data(), p.data.size(), 0,
                         reinterpret_cast<sockaddr*>(&upstream), sizeof(upstream));
            } else if (client_len > 0) {
                ::sendto(down_fd, p.data.data(), p.data.size(), 0,
                         reinterpret_cast<sockaddr*>(&client), client_len);
            }
            ++forwarded;
        }
        queue.swap(still_waiting);

        static Clock::time_point last_resolve = Clock::now();
        if (now - last_resolve > std::chrono::seconds(2)) {
            resolve(args.upstream, upstream);   // за невдачі лишається попередня адреса
            last_resolve = now;
        }

        static Clock::time_point last_report = Clock::now();
        if (now - last_report > std::chrono::seconds(5)) {
            std::cerr << "proxy: передано " << forwarded << ", відкинуто " << dropped
                      << ", продубльовано " << duplicated << ", пошкоджено " << corrupted
                      << '\n';
            last_report = now;
        }
    }
}
