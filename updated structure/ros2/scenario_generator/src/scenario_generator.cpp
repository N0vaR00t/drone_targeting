// scenario_generator — наданий генератор сценаріїв (ДЗ 13). Нода ROS 2.
//
// Цю ноду НАДАНО і вона не потребує змін. Вона заміняє TCP-сервер ДЗ 10/12:
// той самий генератор, але сценарії передаються викликом сервісу ROS 2.
//
// Клієнт сервісу `solve_scenario` (drop_interfaces/srv/SolveScenario):
//   1) щойно сервіс з'являється — фіксований тестовий набір: кожен сценарій
//      з теки missions/ у моделях hover і forward (5 файлів → 10 сценаріїв),
//      один за одним; відповіді порівнюються з еталонами з expected/;
//   2) далі — згенерований сценарій кожні interval_ms мілісекунд.
//
// Параметри (config/generator.yaml):
//   interval_ms          період генерації, мс (3000)
//   response_timeout_ms  скільки чекати відповіді, мс (2000)
//   state_file           файл з останнім виданим номером ("" — не зберігати)
//   seed                 зерно генератора (7)
//   missions_dir, expected_dir — за замовчуванням з share/scenario_generator
//
// Нумерацією володіє генератор: номери зростають на 1 і не повторюються ані
// після перезапуску адаптера, ані після перезапуску генератора (state_file).
// Запит, на який не прийшла відповідь, не повторюється: номер пропускається.
//
// Одночасно в обробці — не більше одного запиту.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <optional>
#include <random>
#include <sstream>
#include <string>
#include <vector>

#include "ament_index_cpp/get_package_share_directory.hpp"
#include "drop_interfaces/srv/solve_scenario.hpp"
#include "rclcpp/rclcpp.hpp"

using namespace std::chrono_literals;
using SolveScenario = drop_interfaces::srv::SolveScenario;
using Clock = std::chrono::steady_clock;

namespace {

struct FixedCase {
    std::string name;                      // "mission-a hover"
    std::string model;
    drop_interfaces::msg::Scenario scenario;
    std::vector<std::string> expected;     // 4 рядки еталонного результату
};

std::vector<std::string> read_lines(const std::string& path) {
    std::vector<std::string> lines;
    std::ifstream in(path);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty()) lines.push_back(line);
    }
    return lines;
}

// Файл сценарію ДЗ 3 → повідомлення. Файли фіксованого набору коректні.
std::optional<drop_interfaces::msg::Scenario> load_scenario(const std::string& path) {
    std::ifstream in(path);
    drop_interfaces::msg::Scenario s;
    int count = 0;
    if (!(in >> s.altitude_m >> s.wind_x >> s.wind_y >> count) || count < 1) return std::nullopt;
    for (int i = 0; i < count; ++i) {
        drop_interfaces::msg::Target t;
        if (!(in >> t.x >> t.y >> t.hp >> t.type)) return std::nullopt;
        s.targets.push_back(t);
    }
    return s;
}

// Рішення → 4 рядки у форматі файлу результату ДЗ 9 (для порівняння з еталоном).
std::vector<std::string> result_lines(const drop_interfaces::msg::Solution& r) {
    char buf[128];
    std::vector<std::string> out;
    std::snprintf(buf, sizeof(buf), "%.2f %.2f", r.impact_x, r.impact_y);
    out.emplace_back(buf);
    std::snprintf(buf, sizeof(buf), "%.2f %.2f", r.release_x, r.release_y);
    out.emplace_back(buf);
    out.push_back(r.ammo);
    std::snprintf(buf, sizeof(buf), "%d %d %d %d", r.destroyed, r.value_sum, r.price, r.net);
    out.emplace_back(buf);
    return out;
}

// Генератор лишається в межах ДЗ 3: висота 50–300 м, вітер до 8 м/с на вісь,
// від 1 до 12 цілей у групі радіусом 150 м, щонайменше одна ціль, яку можна
// знищити з невід'ємним чистим виграшем. Числа — з точністю 0.1, як у файлах.
class Generator {
public:
    explicit Generator(unsigned seed) : rng_(seed) {}

    std::pair<std::string, drop_interfaces::msg::Scenario> next() {
        struct Kind { const char* name; int hp_min; int hp_max; };
        static const Kind kKinds[] = {
            {"PERSONNEL", 5, 25}, {"LOGISTICS", 10, 35}, {"APC", 30, 60},
            {"TANK", 50, 140},    {"RADAR", 40, 120},
        };
        drop_interfaces::msg::Scenario s;
        s.altitude_m = uniform(50.0, 300.0);
        s.wind_x = uniform(-8.0, 8.0);
        s.wind_y = uniform(-8.0, 8.0);
        const int count = std::uniform_int_distribution<int>(1, 12)(rng_);
        const double cx = uniform(-1000.0, 1000.0);
        const double cy = uniform(-1000.0, 1000.0);
        for (int i = 0; i < count; ++i) {
            // Перша ціль — APC/TANK/RADAR з hp ≤ 55: її знищує HE з виграшем ≥ 20.
            const Kind& k = (i == 0) ? kKinds[2 + pick(3)] : kKinds[pick(5)];
            const int hp_max = (i == 0) ? 55 : k.hp_max;
            drop_interfaces::msg::Target t;
            t.x = round1(cx + uniform(-150.0, 150.0));
            t.y = round1(cy + uniform(-150.0, 150.0));
            t.hp = std::uniform_int_distribution<int>(k.hp_min, std::max(k.hp_min, hp_max))(rng_);
            t.type = k.name;
            s.targets.push_back(t);
        }
        return {pick(2) == 0 ? "hover" : "forward", s};
    }

private:
    static double round1(double v) { return std::round(v * 10.0) / 10.0; }
    double uniform(double lo, double hi) {
        return round1(std::uniform_real_distribution<double>(lo, hi)(rng_));
    }
    int pick(int n) { return std::uniform_int_distribution<int>(0, n - 1)(rng_); }

    std::mt19937 rng_;
};

}  // namespace

class ScenarioGenerator : public rclcpp::Node {
public:
    ScenarioGenerator() : Node("scenario_generator") {
        const std::string share = ament_index_cpp::get_package_share_directory("scenario_generator");
        interval_ = std::chrono::milliseconds(declare_parameter<int>("interval_ms", 3000));
        timeout_ = std::chrono::milliseconds(declare_parameter<int>("response_timeout_ms", 2000));
        state_file_ = declare_parameter<std::string>("state_file", "");
        const auto seed = declare_parameter<int>("seed", 7);
        const auto missions = declare_parameter<std::string>("missions_dir", share + "/missions");
        const auto expected = declare_parameter<std::string>("expected_dir", share + "/expected");

        load_fixed(missions, expected);
        last_id_ = load_last_id();
        generator_ = std::make_unique<Generator>(static_cast<unsigned>(seed) ^
                                                 static_cast<unsigned>(last_id_));
        client_ = create_client<SolveScenario>("solve_scenario");
        timer_ = create_wall_timer(100ms, [this] { tick(); });

        RCLCPP_INFO(get_logger(), "%zu фіксованих сценаріїв, інтервал %lld мс, останній номер %ld",
                    fixed_.size(), static_cast<long long>(interval_.count()), last_id_);
    }

private:
    void load_fixed(const std::string& missions, const std::string& expected) {
        std::vector<std::string> files;
        std::error_code ec;
        for (const auto& e : std::filesystem::directory_iterator(missions, ec)) {
            if (e.path().extension() == ".txt") files.push_back(e.path().string());
        }
        std::sort(files.begin(), files.end());
        for (const std::string& f : files) {
            const auto scenario = load_scenario(f);
            if (!scenario) {
                RCLCPP_WARN(get_logger(), "пропущено некоректний файл %s", f.c_str());
                continue;
            }
            const std::string stem = std::filesystem::path(f).stem().string();
            for (const char* model : {"hover", "forward"}) {
                fixed_.push_back({stem + ' ' + model, model, *scenario,
                                  read_lines(expected + "/" + stem + "-" + model + ".txt")});
            }
        }
    }

    long load_last_id() const {
        long id = 0;
        if (!state_file_.empty()) {
            std::ifstream in(state_file_);
            in >> id;
        }
        return id;
    }

    void save_last_id() {
        if (state_file_.empty()) return;
        std::ofstream out(state_file_, std::ios::trunc);
        if (!(out << last_id_ << '\n') && !state_warned_) {
            RCLCPP_WARN(get_logger(), "не вдалося записати %s — номери не збережуться",
                        state_file_.c_str());
            state_warned_ = true;
        }
    }

    void tick() {
        if (pending_) {
            if (Clock::now() - sent_at_ > timeout_) {
                client_->remove_pending_request(pending_request_);
                pending_ = false;
                RCLCPP_WARN(get_logger(), "#%ld: немає відповіді за %lld мс — номер пропущено",
                            pending_id_, static_cast<long long>(timeout_.count()));
            }
            return;                                // не більше одного запиту в обробці
        }
        const bool ready = client_->service_is_ready();
        if (ready != adapter_ready_) {
            adapter_ready_ = ready;
            if (ready) RCLCPP_INFO(get_logger(), "сервіс solve_scenario доступний");
            else RCLCPP_WARN(get_logger(), "сервіс solve_scenario недоступний — очікування");
        }
        if (!ready) return;

        if (next_fixed_ < fixed_.size()) {
            const FixedCase& c = fixed_[next_fixed_++];
            send(c.model, c.scenario, &c);
            if (next_fixed_ == fixed_.size()) next_generated_ = Clock::now() + interval_;
        } else if (Clock::now() >= next_generated_) {
            auto [model, scenario] = generator_->next();
            send(model, scenario, nullptr);
            next_generated_ = Clock::now() + interval_;
        }
    }

    void send(const std::string& model, const drop_interfaces::msg::Scenario& scenario,
              const FixedCase* check) {
        auto request = std::make_shared<SolveScenario::Request>();
        request->id = ++last_id_;
        request->model = model;
        request->scenario = scenario;
        save_last_id();

        pending_ = true;
        pending_id_ = request->id;
        sent_at_ = Clock::now();
        const long id = request->id;
        pending_request_ = client_->async_send_request(
            request, [this, id, check](rclcpp::Client<SolveScenario>::SharedFuture future) {
                pending_ = false;
                on_response(id, check, *future.get());
            }).request_id;
    }

    void on_response(long id, const FixedCase* check, const SolveScenario::Response& res) {
        if (!res.accepted) {
            RCLCPP_WARN(get_logger(), "#%ld відхилено: %s", id, res.error.c_str());
            if (check) report_fixed(false);
            return;
        }
        RCLCPP_INFO(get_logger(), "#%ld → %s у (%.2f, %.2f), R = %.2f", id, res.solution.ammo.c_str(),
                    res.solution.impact_x, res.solution.impact_y, res.solution.radius_m);
        if (!check) return;

        const bool ok = result_lines(res.solution) == check->expected;
        if (!ok) {
            RCLCPP_ERROR(get_logger(), "#%ld %s: результат не збігається з еталоном", id,
                         check->name.c_str());
        }
        report_fixed(ok);
    }

    void report_fixed(bool ok) {
        ++fixed_done_;
        fixed_ok_ += ok ? 1 : 0;
        if (fixed_done_ == fixed_.size()) {
            const bool all = fixed_ok_ == fixed_.size();
            if (all) RCLCPP_INFO(get_logger(), "фіксований набір: %zu/%zu збігів з еталоном",
                                 fixed_ok_, fixed_.size());
            else RCLCPP_ERROR(get_logger(), "фіксований набір: %zu/%zu збігів з еталоном",
                              fixed_ok_, fixed_.size());
        }
    }

    std::vector<FixedCase> fixed_;
    std::size_t next_fixed_ = 0, fixed_done_ = 0, fixed_ok_ = 0;
    std::unique_ptr<Generator> generator_;
    std::chrono::milliseconds interval_{3000}, timeout_{2000};
    std::string state_file_;
    bool state_warned_ = false;
    long last_id_ = 0;

    rclcpp::Client<SolveScenario>::SharedPtr client_;
    rclcpp::TimerBase::SharedPtr timer_;
    bool adapter_ready_ = false;
    bool pending_ = false;
    long pending_id_ = 0;
    int64_t pending_request_ = 0;
    Clock::time_point sent_at_{}, next_generated_{};
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<ScenarioGenerator>());
    rclcpp::shutdown();
    return 0;
}