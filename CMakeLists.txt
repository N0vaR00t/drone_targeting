cmake_minimum_required(VERSION 3.16)
project(DropCalc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build configuration" FORCE)
endif()

option(ENABLE_SANITIZERS "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

if(ENABLE_SANITIZERS AND NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    message(FATAL_ERROR "ENABLE_SANITIZERS requires a GCC- or Clang-compatible compiler")
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(_drop_calc_testing_default ON)
else()
    set(_drop_calc_testing_default OFF)
endif()
option(BUILD_TESTING "Build and run tests as part of the Debug build" ${_drop_calc_testing_default})

add_library(drop_calc_library STATIC core/library.cpp core/provided_coverage.h)
target_include_directories(drop_calc_library
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/core"
)

add_executable(drop_calc app/main.cpp)
target_link_libraries(drop_calc PRIVATE drop_calc_library)

if(BUILD_TESTING)
    include(CTest)
    include(FetchContent)
    FetchContent_Declare(googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG v1.14.0)
    FetchContent_MakeAvailable(googletest)

    add_executable(drop_core_tests
        tests/test_core.cpp
        tests/test_regression.cpp
    )
    target_link_libraries(drop_core_tests PRIVATE drop_calc_library GTest::gtest_main)
    target_compile_definitions(drop_core_tests PRIVATE
        "DATA_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/net\""
    )
    include(GoogleTest)
    gtest_discover_tests(drop_core_tests DISCOVERY_MODE PRE_TEST)

    add_custom_target(check_tests ALL
        COMMAND ${CMAKE_CTEST_COMMAND} --output-on-failure
        DEPENDS drop_core_tests
        WORKING_DIRECTORY "${CMAKE_BINARY_DIR}"
        USES_TERMINAL
        COMMENT "Running DropCalc tests"
    )
endif()

add_subdirectory(adapter)

find_package(Qt6 6.5 QUIET COMPONENTS Quick)
if(Qt6_FOUND)
    qt_standard_project_setup(REQUIRES 6.5)

    file(GLOB DROP_TEST_APP_QML_FILES CONFIGURE_DEPENDS
        RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}"
        "test_app/*.qml"
    )

    qt_add_executable(drop_test_app
        test_app/main.cpp
        test_app/scene_controller.cpp
        test_app/scene_controller.h
    )

    qt_add_qml_module(drop_test_app
        URI DropTestApp
        VERSION 1.0
        QML_FILES ${DROP_TEST_APP_QML_FILES}
    )

    target_link_libraries(drop_test_app PRIVATE Qt6::Quick drop_calc_library)
    target_compile_options(drop_test_app PRIVATE -Wall -Wextra)
else()
    message(STATUS "Qt6 Quick not found; drop_test_app is disabled")
endif()

if(ENABLE_SANITIZERS)
    target_compile_options(drop_calc_library PRIVATE
        -fsanitize=address,undefined
        -fno-omit-frame-pointer
    )
    set(_drop_calc_sanitizer_targets drop_calc)
    if(BUILD_TESTING)
        list(APPEND _drop_calc_sanitizer_targets drop_core_tests)
    endif()
    if(TARGET drop_test_app)
        list(APPEND _drop_calc_sanitizer_targets drop_test_app)
    endif()
    foreach(target IN LISTS _drop_calc_sanitizer_targets)
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
        )
        target_link_options(${target} PRIVATE
            -fsanitize=address,undefined
        )
    endforeach()
endif()
