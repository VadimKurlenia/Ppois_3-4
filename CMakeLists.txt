cmake_minimum_required(VERSION 3.20)
project(Lab4Variant6 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CTest)

# Optional native GCC/gcov instrumentation. No Python is needed.
option(LAB_COVERAGE "Enable line coverage reporting with GCC/gcov" OFF)
if(LAB_COVERAGE)
    if(NOT BUILD_TESTING OR NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        message(FATAL_ERROR "LAB_COVERAGE requires GCC and BUILD_TESTING=ON")
    endif()
    find_program(GCOV_EXECUTABLE NAMES gcov REQUIRED)
    add_compile_options(-O0 -g --coverage)
    add_link_options(--coverage)
endif()

if(MSVC)
    add_compile_options(/utf-8)
endif()

add_library(lab4_model src/menu.cpp)
target_include_directories(lab4_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

add_executable(lab4 src/main.cpp)
target_link_libraries(lab4 PRIVATE lab4_model)

if(BUILD_TESTING)
    # The only test source and the only CTest entry.
    add_executable(lab4_tests tests.cpp)
    target_link_libraries(lab4_tests PRIVATE lab4_model)
    add_test(NAME lab4_tests COMMAND lab4_tests)

    if(LAB_COVERAGE)
        # Multi-config generators place object files in a config subdirectory.
        set(_gcov_config "")
        if(CMAKE_CONFIGURATION_TYPES)
            set(_gcov_config "/$<CONFIG>")
        endif()

        add_custom_target(coverage
            COMMAND "${CMAKE_CTEST_COMMAND}" --output-on-failure
            COMMAND "${GCOV_EXECUTABLE}" --no-output --relative-only
                    --source-prefix "${CMAKE_CURRENT_SOURCE_DIR}"
                    "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/lab4_model.dir${_gcov_config}/src/menu.cpp.gcno"
            COMMAND "${GCOV_EXECUTABLE}" --no-output --relative-only
                    --source-prefix "${CMAKE_CURRENT_SOURCE_DIR}"
                    "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/lab4.dir${_gcov_config}/src/main.cpp.gcno"
            COMMAND "${GCOV_EXECUTABLE}" --no-output --relative-only
                    --source-prefix "${CMAKE_CURRENT_SOURCE_DIR}"
                    "${CMAKE_CURRENT_BINARY_DIR}/CMakeFiles/lab4_tests.dir${_gcov_config}/tests.cpp.gcno"
            DEPENDS lab4 lab4_tests
            WORKING_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}"
            VERBATIM
        )
    endif()
endif()
