cmake_minimum_required(VERSION 3.13)
project(redis-starter-c C)

set(CMAKE_C_STANDARD 23)
set(CMAKE_C_EXTENSIONS OFF)
set(CMAKE_C_STANDARD_REQUIRED ON)

# Export compile_commands.json automatically for clangd!
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Warning flags live in one place so the core library, the `redis` binary and
# every test binary are compiled with exactly the same set.
set(REDIS_WARNING_FLAGS -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wempty-body)

# ---------------------------------------------------------------------------
# Core library: every src/*.c except the entry point, plus vendored afiflib.
#
# Tests link this target instead of re-listing individual .c files, so a new
# source file is picked up automatically. CONFIGURE_DEPENDS makes the build
# system re-run CMake when files are added to or removed from these globs.
# ---------------------------------------------------------------------------
file(GLOB_RECURSE REDIS_CORE_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/*.c"
  "${CMAKE_CURRENT_SOURCE_DIR}/vendor/afiflib/src/*.c"
)
list(FILTER REDIS_CORE_SOURCES EXCLUDE REGEX "/src/main\\.c$")

add_library(redis_core STATIC ${REDIS_CORE_SOURCES})

# PUBLIC: consumers include src/ headers and vendor headers directly.
target_include_directories(redis_core PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/src"
  "${CMAKE_CURRENT_SOURCE_DIR}/vendor/afiflib/include"
)

# PUBLIC: the redis binary and the test binaries must use the same warnings.
target_compile_options(redis_core PUBLIC ${REDIS_WARNING_FLAGS})

set_target_properties(redis_core PROPERTIES
  C_STANDARD 23
  C_STANDARD_REQUIRED ON
)

# ---------------------------------------------------------------------------
# Server binary. Same entry point as before: src/main.c -> build/redis
# ---------------------------------------------------------------------------
add_executable(redis "${CMAKE_CURRENT_SOURCE_DIR}/src/main.c")
target_link_libraries(redis PRIVATE redis_core)

set_target_properties(redis PROPERTIES
  C_STANDARD 23
  C_STANDARD_REQUIRED ON
)

# ---------------------------------------------------------------------------
# Unit tests: opt-in only. The CodeCrafters build never sets BUILD_TESTS.
# ---------------------------------------------------------------------------
option(BUILD_TESTS "Build unit tests" OFF)
if(BUILD_TESTS)
  enable_testing()
  add_subdirectory(tests)
endif()
