cmake_minimum_required(VERSION 3.16)

project(stm32_sim_lab LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra -Wpedantic)
endif()

set(CORE_SOURCES
    core/src/ring_buffer.c
    core/src/ppg_filter.c
    core/src/hr_estimator.c
    core/src/ppg_pipeline.c
    core/src/max30102.c
    core/src/heart_rate_monitor.c
)

set(HOST_SOURCES
    platform/host/synthetic_ppg.c
    platform/host/virtual_max30102.c
    platform/host/hal_host.c
)

add_library(core STATIC ${CORE_SOURCES})
target_include_directories(core PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/core/include
    ${CMAKE_CURRENT_SOURCE_DIR}/hal/include
)

add_library(host_platform STATIC ${HOST_SOURCES})
target_include_directories(host_platform PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/platform/host
)
target_link_libraries(host_platform PUBLIC core)

add_executable(sim platform/host/main_sim.c)
target_link_libraries(sim PRIVATE host_platform)
if(NOT MSVC)
    target_link_libraries(sim PRIVATE m)
endif()

enable_testing()

add_executable(core_tests
    tests/test_main.c
    tests/test_ring_buffer.c
    tests/test_ppg_filter.c
    tests/test_hr_estimator.c
    tests/test_ppg_pipeline.c
    tests/test_max30102.c
    tests/test_hr_monitor.c
)
target_include_directories(core_tests PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/tests
)
target_link_libraries(core_tests PRIVATE host_platform)
if(NOT MSVC)
    target_link_libraries(core_tests PRIVATE m)
endif()

add_test(NAME core_tests COMMAND core_tests)
