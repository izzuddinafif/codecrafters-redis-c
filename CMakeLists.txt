cmake_minimum_required(VERSION 3.13)
project(redis-starter-c C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Export compile_commands.json automatically for clangd!
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

file(GLOB_RECURSE SOURCE_FILES
    "src/*.c"
    "vendor/afiflib/src/*.c"
)

add_executable(redis ${SOURCE_FILES})

target_include_directories(redis PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_SOURCE_DIR}/vendor/afiflib/include"
)

target_compile_options(redis PRIVATE -Wall -Wextra -Wpedantic)
