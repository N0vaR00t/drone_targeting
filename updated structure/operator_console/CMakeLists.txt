cmake_minimum_required(VERSION 3.16)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    project(OperatorConsole LANGUAGES CXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Quick Network)

if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    qt_standard_project_setup(REQUIRES 6.5)
endif()

qt_add_executable(operator_console
    main.cpp
    scenario_record.cpp
    scenario_record.h
    scenario_model.cpp
    scenario_model.h
    link_client.cpp
    link_client.h
)

qt_add_qml_module(operator_console
    URI OperatorConsole
    VERSION 1.0
    QML_FILES
        Main.qml
        SceneView.qml
)

target_include_directories(operator_console
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../net/provided"
)

target_link_libraries(operator_console
    PRIVATE Qt6::Quick Qt6::Network
)