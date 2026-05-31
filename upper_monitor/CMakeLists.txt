find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick Quick3D)

qt_standard_project_setup()

qt_add_executable(upper_monitor
    src/main.cpp
    src/DataController.cpp
    src/TelemetryViewModel.cpp
    src/TcpReceiver.cpp
    include/upper_monitor/DataController.h
    include/upper_monitor/SafeQueue.h
    include/upper_monitor/TelemetryViewModel.h
    include/upper_monitor/TcpReceiver.h
)

qt_add_qml_module(upper_monitor
    URI UpperMonitor
    VERSION 1.0
    QML_FILES
        qml/RobotScene.qml
)

qt_add_big_resources(UPPER_MONITOR_MODEL_RESOURCES
    UpperMonitorModels.qrc
)

target_sources(upper_monitor
    PRIVATE
        ${UPPER_MONITOR_MODEL_RESOURCES}
)

target_include_directories(upper_monitor
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_SOURCE_DIR}/include
)

target_link_libraries(upper_monitor
    PRIVATE
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::Quick3D
)

if(MSVC)
    target_compile_options(upper_monitor PRIVATE /utf-8)
endif()
