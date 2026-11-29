add_library(adapter_logic STATIC protocol.cpp)
target_link_libraries(adapter_logic PUBLIC drop_calc_library)
target_include_directories(adapter_logic PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${CMAKE_CURRENT_SOURCE_DIR}/../net/provided"
)

add_executable(core_adapter main.cpp)
target_link_libraries(core_adapter PRIVATE adapter_logic)

if(BUILD_TESTING)
    add_executable(adapter_logic_tests "${CMAKE_CURRENT_SOURCE_DIR}/../tests/test_adapter.cpp")
    target_link_libraries(adapter_logic_tests PRIVATE adapter_logic GTest::gtest_main)
    include(GoogleTest)
    gtest_discover_tests(adapter_logic_tests DISCOVERY_MODE PRE_TEST)
    add_dependencies(check_tests adapter_logic_tests)
endif()
