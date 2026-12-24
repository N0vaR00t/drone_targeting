# Наданий генератор сценаріїв (ДЗ 13). Пакет НАДАНО і не потребує змін.
cmake_minimum_required(VERSION 3.16)
project(scenario_generator LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(ament_cmake REQUIRED)
find_package(ament_index_cpp REQUIRED)
find_package(rclcpp REQUIRED)
find_package(drop_interfaces REQUIRED)

add_executable(scenario_generator src/scenario_generator.cpp)
target_compile_options(scenario_generator PRIVATE -Wall -Wextra)
target_link_libraries(scenario_generator
  rclcpp::rclcpp ament_index_cpp::ament_index_cpp ${drop_interfaces_TARGETS})

install(TARGETS scenario_generator DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config missions expected DESTINATION share/${PROJECT_NAME})

ament_package()

