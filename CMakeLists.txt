cmake_minimum_required(VERSION 3.16)
project(SofraLink VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# ---------------------------------------------------------------------------
# Third-party libraries (downloaded once at configure time, versions pinned).
#   nlohmann/json : JSON parsing/serialization
#   cpp-httplib   : HTTP server for the REST API
# Both are header-only; we expose them through one INTERFACE target marked SYSTEM
# so their internal warnings never pollute our own -Wall -Wextra output.
# ---------------------------------------------------------------------------
include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
set(JSON_BuildTests OFF CACHE INTERNAL "")
set(JSON_Install OFF CACHE INTERNAL "")
set(HTTPLIB_USE_OPENSSL_IF_AVAILABLE OFF CACHE INTERNAL "")
set(HTTPLIB_USE_ZLIB_IF_AVAILABLE OFF CACHE INTERNAL "")
set(HTTPLIB_USE_BROTLI_IF_AVAILABLE OFF CACHE INTERNAL "")
set(HTTPLIB_USE_ZSTD_IF_AVAILABLE OFF CACHE INTERNAL "")
FetchContent_Declare(nlohmann_json
    URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz)
FetchContent_Declare(httplib
    GIT_REPOSITORY https://github.com/yhirose/cpp-httplib.git
    GIT_TAG v0.26.0
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(nlohmann_json httplib)

find_package(Threads REQUIRED)
find_package(OpenSSL REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(PQ REQUIRED IMPORTED_TARGET libpq)
# libpqxx is linked statically: Ubuntu's libpqxx 7.10 shared library aborts with a
# double free at exit (header inline variables are destroyed twice).
find_library(PQXX_STATIC_LIBRARY NAMES libpqxx.a REQUIRED)
pkg_check_modules(SODIUM REQUIRED IMPORTED_TARGET libsodium)
add_library(sofralink_deps INTERFACE)
target_include_directories(sofralink_deps SYSTEM INTERFACE
    ${nlohmann_json_SOURCE_DIR}/include
    ${httplib_SOURCE_DIR})
target_link_libraries(sofralink_deps INTERFACE
    Threads::Threads
    ${PQXX_STATIC_LIBRARY}
    PkgConfig::PQ
    PkgConfig::SODIUM
    OpenSSL::SSL
    OpenSSL::Crypto)
if(WIN32)
    target_link_libraries(sofralink_deps INTERFACE ws2_32)
    target_compile_definitions(sofralink_deps INTERFACE _WIN32_WINNT=0x0A00)
endif()

# ---------------------------------------------------------------------------
# Core library: everything except main().
# ---------------------------------------------------------------------------
add_library(sofralink_core STATIC
    src/api/ApiServer.cpp
    src/auth/AuthService.cpp
    src/auth/AuthValidation.cpp
    src/auth/OtpService.cpp
    src/auth/RateLimiter.cpp
    src/auth/SessionService.cpp
    src/config/Config.cpp
    src/db/Database.cpp
    src/db/MigrationRunner.cpp
    src/http/AuthRoutes.cpp
    src/http/HttpUtil.cpp
    src/http/WebRoutes.cpp
    src/repositories/PgRepositories.cpp
    src/security/CommonPasswords.cpp
    src/security/PasswordHasher.cpp
    src/security/Phone.cpp
    src/security/Tokens.cpp
)
target_include_directories(sofralink_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(sofralink_core PUBLIC sofralink_deps)

function(sofralink_warnings target)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()
sofralink_warnings(sofralink_core)

add_executable(SofraLink src/main.cpp)
target_link_libraries(SofraLink PRIVATE sofralink_core)
sofralink_warnings(SofraLink)

# ---------------------------------------------------------------------------
# Tests (CTest). Run:  ctest --test-dir build -C Release --output-on-failure
# Tests use plain assert(); Release builds define NDEBUG which would silently
# turn every assert into a no-op, so assertions are force-enabled for tests.
# ---------------------------------------------------------------------------
enable_testing()

set(SOFRALINK_UNIT_TESTS
    config_tests
    deps_smoke_tests
    migration_tests
    security_tests
    repository_tests
    auth_service_tests
    auth_api_tests
    web_routes_tests
    frontend_tests
    startup_tests
)
foreach(test_name IN LISTS SOFRALINK_UNIT_TESTS)
    add_executable(${test_name} tests/unit/${test_name}.cpp)
    target_link_libraries(${test_name} PRIVATE sofralink_core)
    sofralink_warnings(${test_name})
    if(MSVC)
        target_compile_options(${test_name} PRIVATE /UNDEBUG)
    else()
        target_compile_options(${test_name} PRIVATE -UNDEBUG)
    endif()
    add_test(NAME ${test_name} COMMAND ${test_name})
    # Database tests exit with 77 when TEST_DATABASE_URL is not set.
    set_tests_properties(${test_name} PROPERTIES SKIP_RETURN_CODE 77)
    target_compile_definitions(${test_name} PRIVATE
        SOFRALINK_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
endforeach()

# Runs the application itself, so it needs the binary built first.
add_dependencies(startup_tests SofraLink)
target_compile_definitions(startup_tests PRIVATE SOFRALINK_BINARY="$<TARGET_FILE:SofraLink>")
set_tests_properties(startup_tests PROPERTIES TIMEOUT 60)
