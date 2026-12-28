cmake_minimum_required(VERSION 3.16)
project(ring_buffer_filters LANGUAGES C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS OFF)

add_library(sensor_filters STATIC
    libs/ring_buffer.c
    libs/filters.c
    libs/sensor_hub.c
)

target_include_directories(sensor_filters PUBLIC
    ${CMAKE_CURRENT_SOURCE_DIR}/libs/include
)

target_compile_options(sensor_filters PRIVATE
    $<$<C_COMPILER_ID:MSVC>:/W4>
    $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

add_executable(sensor_demo
    src/main.c
)

target_link_libraries(sensor_demo PRIVATE
    sensor_filters
)

target_compile_options(sensor_demo PRIVATE
    $<$<C_COMPILER_ID:MSVC>:/W4>
    $<$<NOT:$<C_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)
