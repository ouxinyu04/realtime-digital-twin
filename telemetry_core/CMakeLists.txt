add_library(telemetry_core STATIC
    src/checksum.cpp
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
