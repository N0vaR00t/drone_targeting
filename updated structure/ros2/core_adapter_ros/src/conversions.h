#ifndef CORE_ADAPTER_ROS_CONVERSIONS_H
#define CORE_ADAPTER_ROS_CONVERSIONS_H

#include "drop_interfaces/msg/scenario.hpp"
#include "drop_interfaces/msg/solution.hpp"
#include "protocol.h"
#include <string>

namespace conv {

std::string to_scenario_text(const drop_interfaces::msg::Scenario& msg);
drop_interfaces::msg::Solution to_msg(const Solution& solution, double radius_m);

} 

#endif