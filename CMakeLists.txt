cmake_minimum_required(VERSION 3.28)

if(NOT DEFINED PROJECT_NAME OR PROJECT_NAME STREQUAL "")
    get_filename_component(PROJECT_NAME "${CMAKE_CURRENT_SOURCE_DIR}" NAME)
endif()

if(NOT PROJECT_NAME MATCHES "^[a-z][a-z0-9_]*$")
    message(FATAL_ERROR
            "Project name '${PROJECT_NAME}' must match ^[a-z][a-z0-9_]*$. "
            "Use a lowercase name starting with a letter.")
endif()

set(PROJECT_VERSION_FILE "${CMAKE_CURRENT_SOURCE_DIR}/VERSION")
if(NOT EXISTS "${PROJECT_VERSION_FILE}")
    message(FATAL_ERROR
            "Required project version file 'VERSION' is missing. "
            "Restore it with the project's major.minor.patch release version.")
endif()

file(READ "${PROJECT_VERSION_FILE}" PROJECT_VERSION)
string(STRIP "${PROJECT_VERSION}" PROJECT_VERSION)
if(NOT PROJECT_VERSION MATCHES "^[0-9]+\\.[0-9]+\\.[0-9]+$")
    message(FATAL_ERROR
            "'VERSION' must contain a major.minor.patch version such as 0.1.0. "
            "Correct the project's VERSION file.")
endif()

project(${PROJECT_NAME} VERSION ${PROJECT_VERSION} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_CXX_SCAN_FOR_MODULES ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR
            "This template requires Clang for C++23 module support. "
            "Configure with -DCMAKE_CXX_COMPILER=clang++.")
endif()

if(NOT CMAKE_GENERATOR MATCHES "Ninja")
    message(FATAL_ERROR
            "C++ module dependency scanning requires Ninja. Configure with -G Ninja.")
endif()

# --- Clang-Tidy Setup (Target-specific to avoid module compiler-driver crashes) ---
find_program(CLANG_TIDY_EXE NAMES clang-tidy)
if(CLANG_TIDY_EXE)
    set(CLANG_TIDY_COMMAND "${CLANG_TIDY_EXE};--config-file=${CMAKE_CURRENT_SOURCE_DIR}/.clang-tidy")
    message(STATUS "Clang-Tidy found: ${CLANG_TIDY_EXE}")
else()
    message(WARNING "clang-tidy not found in PATH; static analysis disabled.")
endif()

option(BUILD_TESTING "Build the dependency-free test executable" OFF)
option(BUILD_BENCHMARKING "Build the benchmarking suite" OFF)

# --- Core Library Target ---
add_library(${PROJECT_NAME})
add_library(${PROJECT_NAME}::${PROJECT_NAME} ALIAS ${PROJECT_NAME})

# --- Dependencies Section ---
find_package(queue REQUIRED)
target_link_libraries(${PROJECT_NAME}
        PUBLIC
        queue::queue
)


target_sources(${PROJECT_NAME}
        PUBLIC
        FILE_SET CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_SOURCE_DIR}/src"
        FILES "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClient.ixx"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClient.Transport.ixx"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Request/Url.ixx"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Request/Chunk.ixx"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Common/HeadersBag.ixx"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Request/RequestPayload.ixx"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Response/Response.ixx"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Response/ErrorResponse.ixx"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Response/ResponseBody.ixx"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Response/ResponseBodyStatus.ixx"
)

target_sources(${PROJECT_NAME}
        PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.Transport.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.Get.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.Post.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.Put.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.Patch.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.Delete.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.Head.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.Push.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/RestClientImpl/RestClient.Pull.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/src/Request/Url.cpp"
)

target_include_directories(${PROJECT_NAME} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_compile_features(${PROJECT_NAME} PUBLIC cxx_std_23)
target_compile_definitions(${PROJECT_NAME} PRIVATE
        PROJECT_NAME="${PROJECT_NAME}"
        PROJECT_VERSION="${PROJECT_VERSION}"
)

# --- Dependencies Section ---
find_package(httplib REQUIRED)

target_link_libraries(${PROJECT_NAME}
        PRIVATE
        httplib::httplib
)


# Embed source text directly into PCM artifacts for self-contained BMIs
target_compile_options(${PROJECT_NAME} PUBLIC
        "-Xclang"
        "-fmodules-embed-all-files"
)

# --- Testing Target ---
if(BUILD_TESTING)
    find_package(GTest REQUIRED)
    enable_testing()
    add_executable(${PROJECT_NAME}_tests
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/RestClientGetTest.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/RestClientPostPutTest.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/RestClientDeleteTest.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/RestClientPatchTest.cpp"
            "${CMAKE_CURRENT_SOURCE_DIR}/tests/RestClientHeadTest.cpp"
    )
    target_link_libraries(${PROJECT_NAME}_tests PRIVATE ${PROJECT_NAME}::${PROJECT_NAME} GTest::gtest GTest::gtest_main httplib::httplib)
    target_compile_features(${PROJECT_NAME}_tests PRIVATE cxx_std_23)
    add_test(NAME ${PROJECT_NAME}_tests COMMAND ${PROJECT_NAME}_tests)
endif()

# --- Benchmarking Target ---
if(BUILD_BENCHMARKING)
    find_package(benchmark REQUIRED)
    add_executable(${PROJECT_NAME}_bench
            "${CMAKE_CURRENT_SOURCE_DIR}/bench/exemple.cpp"
    )
    if(CLANG_TIDY_EXE)
        set_target_properties(${PROJECT_NAME}_bench PROPERTIES CXX_CLANG_TIDY "${CLANG_TIDY_COMMAND}")
    endif()
    target_link_libraries(${PROJECT_NAME}_bench PRIVATE ${PROJECT_NAME}::${PROJECT_NAME} benchmark::benchmark benchmark::benchmark_main)
    target_compile_features(${PROJECT_NAME}_bench PRIVATE cxx_std_23)
endif()


# --- Installation & Export Rules ---
include(GNUInstallDirs)

install(TARGETS ${PROJECT_NAME}
        EXPORT ${PROJECT_NAME}Targets
        ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
        LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
        RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
        FILE_SET CXX_MODULES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/cxx-modules
)

install(EXPORT ${PROJECT_NAME}Targets
        FILE ${PROJECT_NAME}Targets.cmake
        NAMESPACE ${PROJECT_NAME}::
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
        CXX_MODULES_DIRECTORY cxx-modules
)

file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
        "include(\"\${CMAKE_CURRENT_LIST_DIR}/${PROJECT_NAME}Targets.cmake\")\n"
)

install(FILES "${CMAKE_CURRENT_BINARY_DIR}/${PROJECT_NAME}Config.cmake"
        DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/${PROJECT_NAME}
)