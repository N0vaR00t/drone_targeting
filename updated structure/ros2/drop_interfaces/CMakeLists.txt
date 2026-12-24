# Інтерфейси між бортовими нодами (ДЗ 13). Пакет НАДАНО; розширювати — за потреби.
cmake_minimum_required(VERSION 3.16)
project(drop_interfaces)

find_package(ament_cmake REQUIRED)
find_package(rosidl_default_generators REQUIRED)

rosidl_generate_interfaces(${PROJECT_NAME}
  "msg/Target.msg"
  "msg/Scenario.msg"
  "msg/Solution.msg"
  "msg/ScenarioResult.msg"
  "srv/SolveScenario.srv"
)

ament_export_dependencies(rosidl_default_runtime)
ament_package()

