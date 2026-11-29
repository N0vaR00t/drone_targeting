// server — наданий сервер-генератор сценаріїв (ДЗ 10, ДЗ 12). TCP-сервер.
//
// Цей вузол НАДАНО і не потребує змін.
//
//   server [--port 7000] [--interval-ms 1000] [--missions /missions]
//          [--state-file /state/last_id] [--seed 7]
//
// Після під'єднання адаптера ядра сервер надсилає йому TCP-кадри (net_tcp.h):
//   1) фіксований тестовий набір — кожен сценарій із --missions у моделях
//      hover і forward (5 файлів → 10 сценаріїв), одразу один за одним;
//   2) далі — згенерований сценарій кожні --interval-ms мілісекунд.
//
// Вміст кадру:
//   SCENARIO <id> <hover|forward>\n
//   <текст сценарію у форматі ДЗ 3: висота, вітер, кількість, рядки цілей>
//
// Нумерацією володіє сервер: номери зростають на 1 і не повторюються ані після
// перепідключення адаптера, ані після перезапуску самого сервера — останній
// виданий номер зберігається у --state-file.
//
// Одночасно обслуговується один адаптер: нове під'єднання замінює попереднє.

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "../net_tcp.h"

namespace {

using Clock = std::chrono::steady_clock;

struct Args {
    int port = 7000;
    int interval_ms = 1000;
    std::string missions = "/missions";
    std::string state_file;
    unsigned seed = 7;
};

Args parse_args(int argc, char** argv) {
    Args a;
    for (int i = 1; i + 1 < argc; ++i) {
        const std::string opt = argv[i];
        if (opt == "--port")             a.port = std::atoi(argv[++i]);
        else if (opt == "--interval-ms") a.interval_ms = std::atoi(argv[++i]);
        else if (opt == "--missions")    a.missions = argv[++i];
        else if (opt == "--state-file")  a.state_file = argv[++i];
        else if (opt == "--seed")        a.seed = static_cast<unsigned>(std::atoi(argv[++i]));
    }
    return a;
}

struct Scenario {
    std::string model;
    std::string text;
};

std::vector<Scenario> load_fixed(const std::string& dir) {
    std::vector<std::string> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(dir, ec)) {
        if (entry.path().extension() == ".txt") files.push_back(entry.path().string());
    }
    std::sort(files.begin(), files.end());

    std::vector<Scenario> out;
    for (const std::string& f : files) {
        std::ifstream in(f);
        std::ostringstream text;
        text << in.rdbuf();
        for (const char* model : {"hover", "forward"}) out.push_back({model, text.str()});
    }
    return out;
}

// Генератор лишається в межах ДЗ 3: висота 50–300 м, вітер до 8 м/с на вісь,
// від 1 до 12 цілей у групі радіусом 150 м, щонайменше одна ціль, яку можна
// знищити з невід'ємним чистим виграшем.
class Generator {
public:
    explicit Generator(unsigned seed) : rng_(seed) {}

    Scenario next() {
        struct Kind { const char* name; int hp_min; int hp_max; };
        static const Kind kKinds[] = {
            {"PERSONNEL", 5, 25}, {"LOGISTICS", 10, 35}, {"APC", 30, 60},
            {"TANK", 50, 140},    {"RADAR", 40, 120},
        };
        std::ostringstream out;
        out << std::fixed << std::setprecision(1);
        out << uniform(50.0, 300.0) << '\n';
        out << uniform(-8.0, 8.0) << ' ' << uniform(-8.0, 8.0) << '\n';

        const int count = std::uniform_int_distribution<int>(1, 12)(rng_);
        const double cx = uniform(-1000.0, 1000.0);
        const double cy = uniform(-1000.0, 1000.0);
        out << count << '\n';
        for (int i = 0; i < count; ++i) {
            // Перша ціль — APC/TANK/RADAR з hp ≤ 55: її знищує HE з виграшем ≥ 20.
            const Kind& k = (i == 0) ? kKinds[2 + pick(3)] : kKinds[pick(5)];
            const int hp_max = (i == 0) ? 55 : k.hp_max;
            const int hp = std::uniform_int_distribution<int>(k.hp_min, std::max(k.hp_min, hp_max))(rng_);
            out << cx + uniform(-150.0, 150.0) << ' ' << cy + uniform(-150.0, 150.0) << ' ' << hp
                << ' ' << k.name << '\n';
        }
        return {pick(2) == 0 ? "hover" : "forward", out.str()};
    }

private:
    double uniform(double lo, double hi) {
        return std::uniform_real_distribution<double>(lo, hi)(rng_);
    }
    int pick(int n) { return std::uniform_int_distribution<int>(0, n - 1)(rng_); }

    std::mt19937 rng_;
};

long load_last_id(const std::string& path) {
    long id = 0;
    if (!path.empty()) {
        std::ifstream in(path);
        in >> id;
    }
    return id;
}

void save_last_id(const std::string& path, long id) {
    if (path.empty()) return;
    std::ofstream out(path, std::ios::trunc);
    out << id << '\n';
}

}  // namespace

int main(int argc, char** argv) {
    std::signal(SIGPIPE, SIG_IGN);  // запис у закрите з'єднання — помилка, а не завершення
    const Args args = parse_args(argc, argv);
    const std::vector<Scenario> fixed = load_fixed(args.missions);
    long last_id = load_last_id(args.state_file);
    Generator gen(args.seed ^ static_cast<unsigned>(last_id));

    const int listen_fd = ::socket(AF_INET, SOCK_STREAM, 0);
    int yes = 1;
    ::setsockopt(listen_fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    addr.sin_port = htons(static_cast<uint16_t>(args.port));
    if (::bind(listen_fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0 ||
        ::listen(listen_fd, 4) < 0) {
        std::perror("server: bind/listen");
        return 1;
    }
    std::cerr << "server: TCP 0.0.0.0:" << args.port << ", " << fixed.size()
              << " фіксованих сценаріїв, інтервал " << args.interval_ms << " мс, останній номер "
              << last_id << '\n';

    int conn = -1;
    Clock::time_point next_generated = Clock::now();

    auto send_scenario = [&](const Scenario& s) {
        const long id = last_id + 1;
        const std::string payload =
            "SCENARIO " + std::to_string(id) + ' ' + s.model + '\n' + s.text;
        if (!net_tcp::send_frame(conn, payload)) {
            std::cerr << "server: з'єднання з адаптером втрачено\n";
            ::close(conn);
            conn = -1;
            return;
        }
        last_id = id;
        save_last_id(args.state_file, last_id);
        std::cerr << "server: #" << id << ' ' << s.model << " надіслано\n";
    };

    for (;;) {
        const auto wait = std::max(Clock::duration::zero(), next_generated - Clock::now());
        const auto wait_us = std::chrono::duration_cast<std::chrono::microseconds>(wait).count();
        timeval tv{};
        tv.tv_sec = static_cast<time_t>(wait_us / 1000000);
        tv.tv_usec = static_cast<suseconds_t>(wait_us % 1000000);

        fd_set set;
        FD_ZERO(&set);
        FD_SET(listen_fd, &set);
        if (conn >= 0) FD_SET(conn, &set);
        const int ready = ::select(std::max(listen_fd, conn) + 1, &set, nullptr, nullptr, &tv);

        if (ready > 0 && FD_ISSET(listen_fd, &set)) {
            const int fresh = ::accept(listen_fd, nullptr, nullptr);
            if (fresh >= 0) {
                if (conn >= 0) ::close(conn);
                conn = fresh;
                std::cerr << "server: адаптер під'єднався\n";
                for (const Scenario& s : fixed) {
                    if (conn >= 0) send_scenario(s);
                }
                next_generated = Clock::now() + std::chrono::milliseconds(args.interval_ms);
            }
        }
        if (ready > 0 && conn >= 0 && FD_ISSET(conn, &set)) {
            char buf[256];  // адаптер нічого не надсилає; 0 байтів — з'єднання закрито
            if (::recv(conn, buf, sizeof(buf), 0) <= 0) {
                std::cerr << "server: адаптер від'єднався\n";
                ::close(conn);
                conn = -1;
            }
        }
        if (Clock::now() >= next_generated) {
            if (conn >= 0) send_scenario(gen.next());
            next_generated = Clock::now() + std::chrono::milliseconds(args.interval_ms);
        }
    }
}
