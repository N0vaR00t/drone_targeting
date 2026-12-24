cmake_minimum_required(VERSION 3.16)
project(core_adapter_ros LANGUAGES CXX)

find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(drop_interfaces REQUIRED)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(PROJECT_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../..")
set(BUILD_TESTING OFF)
add_subdirectory("${PROJECT_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/project" EXCLUDE_FROM_ALL)

add_executable(core_adapter_node
  src/core_adapter_node.cpp
  src/conversions.cpp
  src/udp_endpoint.cpp
)
target_include_directories(core_adapter_node PRIVATE
  "${PROJECT_ROOT}/net/provided"
)
target_compile_options(core_adapter_node PRIVATE -Wall -Wextra)
target_link_libraries(core_adapter_node PRIVATE
  adapter_logic
  rclcpp::rclcpp
  ${drop_interfaces_TARGETS}
)

install(TARGETS core_adapter_node DESTINATION lib/${PROJECT_NAME})
install(DIRECTORY config launch DESTINATION share/${PROJECT_NAME})

ament_package()