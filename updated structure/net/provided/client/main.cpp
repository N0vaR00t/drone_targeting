// client — наданий наземний клієнт (ДЗ 10). UDP, схема «запит/відповідь».
//
// Цей вузол НАДАНО і не потребує змін. У ДЗ 12 його замінює операторський
// застосунок на Qt, що працює за тим самим протоколом.
//
//   client [--host proxy] [--port 9500] [--missions /missions]
//          [--expected /expected] [--count 20] [--timeout-s 180]
//
// Що робить:
//   - раз на секунду надсилає STATUS і дізнається діапазон історії;
//   - завантажує сценарії по одному, починаючи з найстарішого доступного:
//     GET <id> -1, далі — повторні запити лише відсутніх частин;
//   - перевіряє кожен зібраний запис: структуру, а для сценаріїв
//     фіксованого набору — збіг результату з еталоном з --expected;
//   - перевіряє, що номер, який вибув з історії, дає ERR … EXPIRED;
//   - разом з кожним STATUS надсилає некоректний запит: адаптер має
//     ігнорувати його й працювати далі.
//
// Завершується після --count зібраних сценаріїв: код 0 — усе гаразд,
// 1 — помилки, 2 — вичерпано --timeout-s.

#include <arpa/inet.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iterator>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "../net_codec.h"
#include "../net_tcp.h"

namespace {

using Clock = std::chrono::steady_clock;
using std::chrono::milliseconds;

struct Args {
    std::string host = "proxy";
    int port = 9500;
    std::string missions = "/missions";
    std::string expected = "/expected";
    int count = 20;
    int timeout_s = 180;
};

Args parse_args(int argc, char** argv) {
    Args a;
    for (int i = 1; i + 1 < argc; ++i) {
        const std::string opt = argv[i];
        if (opt == "--host")           a.host = argv[++i];
        else if (opt == "--port")      a.port = std::atoi(argv[++i]);
        else if (opt == "--missions")  a.missions = argv[++i];
        else if (opt == "--expected")  a.expected = argv[++i];
        else if (opt == "--count")     a.count = std::atoi(argv[++i]);
        else if (opt == "--timeout-s") a.timeout_s = std::atoi(argv[++i]);
    }
    return a;
}

std::string read_file(const std::string& path) {
    std::ifstream in(path);
    std::ostringstream all;
    all << in.rdbuf();
    return all.str();
}

// Непорожні рядки тексту, з'єднані '\n' — щоб порівняння не залежало від
// завершального переведення рядка.
std::string normalize(const std::string& text) {
    std::istringstream in(text);
    std::string line, out;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) out += line + '\n';
    }
    return out;
}

// Фіксований набір: «модель + текст сцени» → очікуваний результат.
struct FixedCase {
    std::string name;
    std::string expected;
    bool seen = false;
};

std::map<std::string, FixedCase> load_fixed(const Args& a) {
    std::map<std::string, FixedCase> out;
    std::error_code ec;
    for (const auto& e : std::filesystem::directory_iterator(a.missions, ec)) {
        if (e.path().extension() != ".txt") continue;
        const std::string stem = e.path().stem().string();
        const std::string scene = normalize(read_file(e.path().string()));
        for (const std::string model : {"hover", "forward"}) {
            const std::string exp = a.expected + "/" + stem + "-" + model + ".txt";
            out[model + '\n' + scene] = {stem + '/' + model, normalize(read_file(exp))};
        }
    }
    return out;
}

std::vector<std::string> split_words(const std::string& s) {
    std::istringstream in(s);
    std::vector<std::string> w;
    std::string x;
    while (in >> x) w.push_back(x);
    return w;
}

class Client {
public:
    Client(const Args& args, int fd, const sockaddr_in& peer)
        : args_(args), fd_(fd), peer_(peer), fixed_(load_fixed(args)) {}

    int run();

private:
    struct Fetch {
        long id = 0;
        int total = -1;
        std::map<int, std::string> parts;
        int attempts = 0;
        Clock::time_point last_request;
    };

    void send(const std::string& payload) {
        const std::string raw = net_codec::encode_datagram(payload);
        ::sendto(fd_, raw.data(), raw.size(), 0, reinterpret_cast<const sockaddr*>(&peer_),
                 sizeof(peer_));
    }
    void send_raw(const std::string& raw) {
        ::sendto(fd_, raw.data(), raw.size(), 0, reinterpret_cast<const sockaddr*>(&peer_),
                 sizeof(peer_));
    }

    void on_payload(const std::string& payload);
    void request_missing();
    void finish_fetch();
    bool verify(long id, const std::vector<std::string>& lines);

    const Args& args_;
    int fd_;
    sockaddr_in peer_;
    std::map<std::string, FixedCase> fixed_;

    long oldest_ = 0, newest_ = 0, next_id_ = 0, first_oldest_ = 0;
    bool fetching_ = false;
    Fetch fetch_;
    long probe_id_ = 0;
    bool probe_ok_ = false;
    int completed_ = 0, errors_ = 0, corrupted_ = 0, expired_ = 0;
};

void Client::on_payload(const std::string& payload) {
    const std::vector<std::string> w = split_words(payload);
    if (w.empty()) return;

    if (w[0] == "STATE" && w.size() == 3) {
        oldest_ = std::atol(w[1].c_str());
        newest_ = std::atol(w[2].c_str());
        if (oldest_ == 0) return;  // історія порожня
        if (first_oldest_ == 0) first_oldest_ = oldest_;
        if (next_id_ == 0) next_id_ = oldest_;
        if (next_id_ < oldest_) {
            std::cout << "client: пропущено " << (oldest_ - next_id_)
                      << " сценаріїв, що вибули з історії\n";
            next_id_ = oldest_;
        }
        if (fetching_ && fetch_.id < oldest_) fetching_ = false;  // поточний уже вибув
        if (!probe_ok_ && oldest_ > first_oldest_) {
            probe_id_ = first_oldest_;  // уже вибув з історії; повторюємо до відповіді
            send("GET " + std::to_string(probe_id_) + " -1");
        }
        return;
    }

    if (w[0] == "ERR" && w.size() >= 3) {
        const long id = std::atol(w[1].c_str());
        if (id == probe_id_ && w[2] == "EXPIRED") {
            probe_ok_ = true;
            std::cout << "client: #" << id << " → ERR EXPIRED (як очікувалося)\n";
        }
        if (fetching_ && id == fetch_.id) {
            ++expired_;
            std::cout << "client: #" << id << " → ERR " << w[2] << ", пропущено\n";
            fetching_ = false;
            next_id_ = std::max(next_id_, id + 1);  // next_id_ ніколи не рухається назад
        }
        return;
    }

    // DATA <id> <part> <total> <рядок> — рядок може містити пробіли.
    if (w[0] == "DATA" && w.size() >= 4 && fetching_) {
        const long id = std::atol(w[1].c_str());
        const int part = std::atoi(w[2].c_str());
        const int total = std::atoi(w[3].c_str());
        if (id != fetch_.id || total <= 0 || part < 0 || part >= total) return;
        if (fetch_.total != -1 && fetch_.total != total) return;
        fetch_.total = total;
        std::size_t pos = 0;
        for (int i = 0; i < 4; ++i) pos = payload.find(' ', pos) + 1;
        fetch_.parts[part] = payload.substr(pos);
        if (static_cast<int>(fetch_.parts.size()) == fetch_.total) finish_fetch();
    }
}

void Client::request_missing() {
    const std::string id = std::to_string(fetch_.id);
    if (fetch_.total < 0) {
        send("GET " + id + " -1");
    } else {
        for (int p = 0; p < fetch_.total; ++p) {
            if (!fetch_.parts.count(p)) send("GET " + id + " " + std::to_string(p));
        }
    }
    fetch_.last_request = Clock::now();
}

bool Client::verify(long id, const std::vector<std::string>& lines) {
    // model, altitude, wind, count, count×ціль, 4 рядки результату, радіус
    if (lines.size() < 9) return false;
    const int count = std::atoi(lines[3].c_str());
    if (count < 1 || static_cast<int>(lines.size()) != count + 9) return false;
    if (lines[0] != "hover" && lines[0] != "forward") return false;

    std::string scene_key = lines[0] + '\n', result;
    for (int i = 1; i < 4 + count; ++i) scene_key += lines[static_cast<std::size_t>(i)] + '\n';
    for (int i = 4 + count; i < 8 + count; ++i) result += lines[static_cast<std::size_t>(i)] + '\n';

    std::cout << "client: #" << id << ' ' << lines[0] << ", цілей " << count << " → "
              << lines[static_cast<std::size_t>(6 + count)] << " у ("
              << lines[static_cast<std::size_t>(4 + count)] << "), R = " << lines.back();
    auto it = fixed_.find(scene_key);
    if (it != fixed_.end()) {
        const bool ok = (it->second.expected == result);
        it->second.seen = it->second.seen || ok;
        std::cout << "  [" << it->second.name << (ok ? ": збіг з еталоном]" : ": НЕ ЗБІГАЄТЬСЯ]");
        std::cout << '\n';
        return ok;
    }
    std::cout << '\n';
    return true;
}

void Client::finish_fetch() {
    std::vector<std::string> lines;
    for (const auto& [part, line] : fetch_.parts) lines.push_back(line);
    if (!verify(fetch_.id, lines)) {
        ++errors_;
        std::cout << "client: #" << fetch_.id << " — некоректний запис\n";
    }
    ++completed_;
    fetching_ = false;
    next_id_ = std::max(next_id_, fetch_.id + 1);
}

int Client::run() {
    timeval tv{0, 100000};  // 100 мс: цикл не блокується довше
    ::setsockopt(fd_, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));

    // Некоректні запити: адаптер має їх ігнорувати.
    const std::string garbage[] = {"HELLO", "GET not-a-number -1", "GET 1 999999", "STATUS now"};
    std::size_t garbage_index = 0;

    const auto deadline = Clock::now() + std::chrono::seconds(args_.timeout_s);
    Clock::time_point last_status{};
    while (completed_ < args_.count) {
        const auto now = Clock::now();
        if (now > deadline) {
            std::cout << "client: вичерпано час очікування\n";
            return 2;
        }
        if (now - last_status >= milliseconds(1000)) {
            const std::string& bad = garbage[garbage_index++ % std::size(garbage)];
            if (garbage_index % 2 == 0) send_raw(bad); else send(bad);   // без CRC і з CRC
            send("STATUS");
            last_status = now;
        }
        if (!fetching_ && next_id_ > 0 && next_id_ <= newest_) {
            fetch_ = Fetch{};
            fetch_.id = next_id_;
            fetching_ = true;
            request_missing();
        } else if (fetching_ && now - fetch_.last_request >= milliseconds(500)) {
            if (++fetch_.attempts > 8) {
                std::cout << "client: #" << fetch_.id << " — спроби вичерпано, повтор пізніше\n";
                fetching_ = false;  // next_id_ не змінюється: спробуємо після нового STATE
            } else {
                request_missing();
            }
        }

        char buf[2048];
        const ssize_t n = ::recv(fd_, buf, sizeof(buf), 0);
        if (n <= 0) continue;
        std::string payload;
        if (!net_codec::decode_datagram(std::string(buf, static_cast<std::size_t>(n)), payload)) {
            ++corrupted_;
            continue;
        }
        on_payload(payload);
    }

    int fixed_seen = 0;
    for (const auto& [key, c] : fixed_) fixed_seen += c.seen ? 1 : 0;
    std::cout << "client: зібрано " << completed_ << ", некоректних " << errors_
              << ", пропущено " << expired_ << ", відкинуто пошкоджених датаграм " << corrupted_
              << "; фіксованих збігів " << fixed_seen << '/' << fixed_.size()
              << "; EXPIRED " << (probe_ok_ ? "перевірено" : "НЕ перевірено") << '\n';
    const bool ok = errors_ == 0 && fixed_seen == static_cast<int>(fixed_.size()) && probe_ok_;
    std::cout << (ok ? "client: OK\n" : "client: FAIL\n");
    return ok ? 0 : 1;
}

}  // namespace

int main(int argc, char** argv) {
    const Args args = parse_args(argc, argv);
    sockaddr_in peer{};
    for (int attempt = 0; !net_tcp::resolve_ipv4(args.host, args.port, peer); ++attempt) {
        if (attempt >= 30) {
            std::cerr << "client: не вдалося визначити адресу " << args.host << '\n';
            return 1;
        }
        ::usleep(500000);
    }
    const int fd = ::socket(AF_INET, SOCK_DGRAM, 0);
    if (fd < 0) {
        std::perror("socket");
        return 1;
    }
    Client client(args, fd, peer);
    const int rc = client.run();
    ::close(fd);
    return rc;
}
