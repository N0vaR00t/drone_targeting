#include "adapter.h"
#include "conversions.h"
#include "protocol.h"
#include "udp_endpoint.h"
#include "drop_interfaces/msg/scenario_result.hpp"
#include "drop_interfaces/srv/solve_scenario.hpp"
#include "net_codec.h"
#include "rclcpp/rclcpp.hpp"
#include <chrono>
#include <cstdint>
#include <limits>
#include <memory>
#include <stdexcept>
#include <string>
#include <system_error>
#include <utility>

using SolveScenario = drop_interfaces::srv::SolveScenario;
using ScenarioResult = drop_interfaces::msg::ScenarioResult;

class CoreAdapterNode : public rclcpp::Node {
    
public:

    CoreAdapterNode() : rclcpp::Node("core_adapter_node") {

        const int history_size = declare_parameter<int>("history_size", 16);
        const int udp_port = declare_parameter<int>("udp_port", 9000);
        const int poll_interval_ms = declare_parameter<int>("poll_interval_ms", 10);

        if (history_size <= 0) {
            throw std::invalid_argument("Розмір історії має бути додатним.");
        }
        if (udp_port <= 0 || udp_port > 65535) {
            throw std::invalid_argument("Порт UDP має бути в діапазоні 1..65535.");
        }
        if (poll_interval_ms <= 0) {
            throw std::invalid_argument("Інтервал опитування UDP має бути додатним.");
        }

        history_ = std::make_unique<History>(static_cast<std::size_t>(history_size));
        udp_ = std::make_unique<UdpEndpoint>(static_cast<std::uint16_t>(udp_port));
        results_ = create_publisher<ScenarioResult>("results", 10);
        service_ = create_service<SolveScenario>("solve_scenario",
            [this](const std::shared_ptr<SolveScenario::Request> request, std::shared_ptr<SolveScenario::Response> response) {
                on_solve(*request, *response);
            });
            
        udp_timer_ = create_wall_timer(
            std::chrono::milliseconds(poll_interval_ms), [this] { poll_udp(); });
    }

private:
    void on_solve(const SolveScenario::Request& request, SolveScenario::Response& response) {
        response.accepted = false;

        if (request.id <= 0 ||
            static_cast<std::uint64_t>(request.id) >
                static_cast<std::uint64_t>(std::numeric_limits<long>::max())) {
            response.error = "Номер сценарію має бути додатним цілим числом у підтримуваному діапазоні.";
            return;
        }

        const long id = static_cast<long>(request.id);
        if (id <= history_->newest()) {
            response.error = "Номер сценарію " + std::to_string(id) + " має бути більшим за найновіший номер " + std::to_string(history_->newest()) + ".";
            return;
        }

        std::string error;
        auto computed = compute_record(
            id, request.model, conv::to_scenario_text(request.scenario), error);
        if (!computed) {
            response.error = std::move(error);
            return;
        }

        response.solution = conv::to_msg(computed->solution, computed->radius_m);
        response.error.clear();
        history_->add(std::move(computed->record));
        response.accepted = true;

        ScenarioResult result;
        result.id = request.id;
        result.model = request.model;
        result.scenario = request.scenario;
        result.solution = response.solution;
        results_->publish(result);
    }

    void poll_udp() {
        try {
            const auto datagram = udp_->receive();
            if (!datagram) return;
            if (datagram->data.size() > net_codec::kMaxDatagram) {
                RCLCPP_WARN(get_logger(), "Відкинуто завелику UDP-датаграму.");
                return;
            }

            std::string request;
            if (!net_codec::decode_datagram(datagram->data, request)) {
                RCLCPP_DEBUG(get_logger(), "Відкинуто некоректну UDP-датаграму.");
                return;
            }
            for (const std::string& reply : handle_request(request, *history_)) {
                udp_->send_to(net_codec::encode_datagram(reply), *datagram);
            }

        } catch (const std::system_error& error) {
            RCLCPP_ERROR(get_logger(), "Помилка введення-виведення UDP: %s", error.what());
        } catch (const std::length_error& error) {
            RCLCPP_ERROR(get_logger(), "UDP-відповідь відхилено: %s", error.what());
        } catch (const std::runtime_error& error) {
            RCLCPP_ERROR(get_logger(), "Не вдалося надіслати UDP-відповідь: %s", error.what());
        }
    }

    std::unique_ptr<History> history_;
    std::unique_ptr<UdpEndpoint> udp_;
    rclcpp::Publisher<ScenarioResult>::SharedPtr results_;
    rclcpp::Service<SolveScenario>::SharedPtr service_;
    rclcpp::TimerBase::SharedPtr udp_timer_;
};

int main(int argc, char** argv) {
    rclcpp::init(argc, argv);
    rclcpp::spin(std::make_shared<CoreAdapterNode>());
    rclcpp::shutdown();
    return 0;
}