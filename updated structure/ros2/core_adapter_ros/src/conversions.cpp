#include "conversions.h"
#include <iomanip>
#include <sstream>

namespace conv {

std::string to_scenario_text(const drop_interfaces::msg::Scenario& msg) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1);
    out << msg.altitude_m << '\n' << msg.wind_x << ' ' << msg.wind_y << '\n';
    out << msg.targets.size() << '\n';
    for (const auto& target : msg.targets) {
        out << target.x << ' ' << target.y << ' ' << target.hp << ' ' << target.type << '\n';
    }
    return out.str();
}

drop_interfaces::msg::Solution to_msg(const Solution& solution, double radius_m) {
    drop_interfaces::msg::Solution msg;
    msg.impact_x = solution.impact.getX();
    msg.impact_y = solution.impact.getY();
    msg.release_x = solution.release.getX();
    msg.release_y = solution.release.getY();
    msg.ammo = solution.weapon_name;
    msg.radius_m = radius_m;
    msg.destroyed = solution.destroyed;
    msg.value_sum = solution.value_sum;
    msg.price = solution.weapon_price;
    msg.net = solution.net;
    return msg;
}

} 