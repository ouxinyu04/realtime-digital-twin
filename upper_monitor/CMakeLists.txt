find_package(Qt6 REQUIRED COMPONENTS Core Gui Network Qml Quick Quick3D Sql Test)

qt_standard_project_setup()

qt_add_executable(upper_monitor
    src/main.cpp
    src/AlarmCenter.cpp
    src/AlarmCenterRules.cpp
    src/ConfigManager.cpp
    src/DataController.cpp
    src/DeviceStatusMonitor.cpp
    src/Logger.cpp
    src/RobotListModel.cpp
    src/TelemetryStatsCollector.cpp
    src/TelemetryHistoryStore.cpp
    src/TelemetryViewModel.cpp
    src/TcpReceiver.cpp
    src/VideoEncoder.cpp
    src/ViewerClient.cpp
    include/upper_monitor/AlarmCenter.h
    include/upper_monitor/ConfigManager.h
    include/upper_monitor/DataController.h
    include/upper_monitor/DeviceStatusMonitor.h
    include/upper_monitor/Logger.h
    include/upper_monitor/RobotListModel.h
    include/upper_monitor/SafeQueue.h
    include/upper_monitor/TelemetryStatsCollector.h
    include/upper_monitor/TelemetryHistoryStore.h
    include/upper_monitor/TelemetryViewModel.h
    include/upper_monitor/TcpReceiver.h
    include/upper_monitor/VideoEncoder.h
    include/upper_monitor/ViewerClient.h
)

qt_add_qml_module(upper_monitor
    URI UpperMonitor
    VERSION 1.0
    QML_FILES
        qml/RobotEntity.qml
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
        telemetry_core
        Qt6::Core
        Qt6::Gui
        Qt6::Network
        Qt6::Qml
        Qt6::Quick
        Qt6::Quick3D
        Qt6::Sql
)

if(MSVC)
    target_compile_options(upper_monitor PRIVATE /utf-8)
endif()

if(BUILD_TESTING)
    qt_add_executable(stage10_tests
        tests/Stage10Tests.cpp
        src/RobotListModel.cpp
        src/ViewerClient.cpp
        include/upper_monitor/RobotListModel.h
        include/upper_monitor/ViewerClient.h
    )
    target_include_directories(stage10_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
    target_link_libraries(stage10_tests PRIVATE telemetry_core Qt6::Core Qt6::Network Qt6::Test)
    if(MSVC)
        target_compile_options(stage10_tests PRIVATE /utf-8)
    endif()
    add_test(NAME stage10_tests COMMAND stage10_tests)
    set_tests_properties(stage10_tests PROPERTIES
        ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")

    qt_add_executable(alarm_center_tests
        tests/AlarmCenterTests.cpp
        src/AlarmCenterRules.cpp
    )

    target_include_directories(alarm_center_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/include
    )

    target_link_libraries(alarm_center_tests
        PRIVATE
            Qt6::Core
            Qt6::Test
    )

    if(MSVC)
        target_compile_options(alarm_center_tests PRIVATE /utf-8)
    endif()

    add_test(NAME alarm_center_tests COMMAND alarm_center_tests)
    set_tests_properties(alarm_center_tests
        PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    qt_add_executable(config_manager_tests
        tests/ConfigManagerTests.cpp
        src/ConfigManager.cpp
    )

    target_include_directories(config_manager_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/include
    )

    target_link_libraries(config_manager_tests
        PRIVATE
            Qt6::Core
            Qt6::Test
    )

    if(MSVC)
        target_compile_options(config_manager_tests PRIVATE /utf-8)
    endif()

    add_test(NAME config_manager_tests COMMAND config_manager_tests)
    set_tests_properties(config_manager_tests
        PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    qt_add_executable(telemetry_history_tests
        tests/TelemetryHistoryStoreTests.cpp
        src/TelemetryHistoryStore.cpp
        include/upper_monitor/TelemetryHistoryStore.h
    )

    target_include_directories(telemetry_history_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/include
    )

    target_link_libraries(telemetry_history_tests
        PRIVATE
            telemetry_core
            Qt6::Core
            Qt6::Sql
            Qt6::Test
    )

    if(MSVC)
        target_compile_options(telemetry_history_tests PRIVATE /utf-8)
    endif()

    add_test(NAME telemetry_history_tests COMMAND telemetry_history_tests)
    set_tests_properties(telemetry_history_tests
        PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    qt_add_executable(logger_tests
        tests/LoggerTests.cpp
        src/Logger.cpp
        include/upper_monitor/Logger.h
    )

    target_include_directories(logger_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/include
    )

    target_link_libraries(logger_tests
        PRIVATE
            Qt6::Core
            Qt6::Test
    )

    if(MSVC)
        target_compile_options(logger_tests PRIVATE /utf-8)
    endif()

    add_test(NAME logger_tests COMMAND logger_tests)
    set_tests_properties(logger_tests
        PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    qt_add_executable(performance_metrics_tests
        tests/PerformanceMetricsTests.cpp
    )

    target_include_directories(performance_metrics_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/include
    )

    target_link_libraries(performance_metrics_tests
        PRIVATE
            telemetry_core
            Qt6::Core
            Qt6::Test
    )

    if(MSVC)
        target_compile_options(performance_metrics_tests PRIVATE /utf-8)
    endif()

    add_test(NAME performance_metrics_tests COMMAND performance_metrics_tests)
    set_tests_properties(performance_metrics_tests
        PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )

    qt_add_executable(tcp_receiver_tests
        tests/TcpReceiverTests.cpp
        src/DataController.cpp
        src/TcpReceiver.cpp
        src/VideoEncoder.cpp
        include/upper_monitor/DataController.h
        include/upper_monitor/SafeQueue.h
        include/upper_monitor/TcpReceiver.h
        include/upper_monitor/VideoEncoder.h
    )

    target_include_directories(tcp_receiver_tests
        PRIVATE
            ${CMAKE_CURRENT_SOURCE_DIR}/include
            ${CMAKE_SOURCE_DIR}/include
    )

    target_link_libraries(tcp_receiver_tests
        PRIVATE
            telemetry_core
            Qt6::Core
            Qt6::Network
            Qt6::Test
    )

    if(MSVC)
        target_compile_options(tcp_receiver_tests PRIVATE /utf-8)
    endif()

    add_test(NAME tcp_receiver_tests COMMAND tcp_receiver_tests)
    set_tests_properties(tcp_receiver_tests
        PROPERTIES
            ENVIRONMENT_MODIFICATION "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>"
    )
endif()
