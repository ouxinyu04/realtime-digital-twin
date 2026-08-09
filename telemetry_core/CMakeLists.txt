add_library(telemetry_core STATIC
    src/checksum.cpp
    src/server_protocol.cpp
    src/server_stream_parser.cpp
    src/stream_parser.cpp
    src/wire_protocol.cpp
)

target_include_directories(telemetry_core
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
)

target_compile_features(telemetry_core PUBLIC cxx_std_17)

if(MSVC)
    target_compile_options(telemetry_core PRIVATE /W4 /utf-8)
else()
    target_compile_options(telemetry_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(BUILD_TESTING)
    find_package(GTest QUIET)
endif()

if(BUILD_TESTING AND GTest_FOUND)
    add_executable(telemetry_core_tests
        tests/ServerProtocolTests.cpp
        tests/StreamParserTests.cpp
        tests/WireProtocolTests.cpp
    )

    target_include_directories(telemetry_core_tests
        PRIVATE
            ${PROJECT_SOURCE_DIR}/include
    )

    target_link_libraries(telemetry_core_tests
        PRIVATE
            telemetry_core
            GTest::gtest_main
    )

    if(MSVC)
        target_compile_options(telemetry_core_tests
            PRIVATE /W4 /utf-8)
    else()
        target_compile_options(telemetry_core_tests
            PRIVATE -Wall -Wextra -Wpedantic)
    endif()

    include(GoogleTest)
    gtest_discover_tests(telemetry_core_tests)
endif()
