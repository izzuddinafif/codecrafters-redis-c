# Unit tests.
#
# Every file matching tests/*_test.c becomes its own executable, named after
# the file, and is registered with CTest under the same name:
#
#   tests/parser_test.c  ->  build-debug/tests/parser_test
#                        ->  ctest -R parser_test
#
# Adding a test file needs no change to this file: CONFIGURE_DEPENDS re-globs
# the directory and the build system re-runs CMake when the set of test files
# changes.
#
# This directory is only added when the root CMakeLists.txt is configured with
# -DBUILD_TESTS=ON; the CodeCrafters build never sets it.

file(GLOB REDIS_TEST_SOURCES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/*_test.c"
)

foreach(test_source IN LISTS REDIS_TEST_SOURCES)
  get_filename_component(test_name "${test_source}" NAME_WE)

  add_executable(${test_name} "${test_source}")

  # Pulls in src/ and vendor/ include dirs plus the shared warning flags
  # (redis_core exposes both as PUBLIC).
  target_link_libraries(${test_name} PRIVATE redis_core)

  # Lets tests include each other's headers, e.g. "test_util.h".
  target_include_directories(${test_name} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}"
  )

  set_target_properties(${test_name} PROPERTIES
    C_STANDARD 23
    C_STANDARD_REQUIRED ON
    # build-debug/tests/<test_name>
    RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
  )

  add_test(NAME ${test_name} COMMAND ${test_name})
endforeach()
