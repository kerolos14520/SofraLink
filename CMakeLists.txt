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
# Core library: every service implementation lives here (single shared target).
# A source is added automatically once its file exists in the repo, so each
# member's PR only needs to add the file itself (no CMake edits, fewer conflicts).
# Member 1 will add MatchingEngine/ApiServer and the JSON/HTTP dependencies
# (nlohmann/json, cpp-httplib) centrally here.
# ---------------------------------------------------------------------------
set(SOFRALINK_CORE_CANDIDATES
    src/config/Config.cpp
    src/auth/AuthService.cpp
    src/auth/AuthValidation.cpp
    src/auth/OtpService.cpp
    src/auth/RateLimiter.cpp
    src/auth/SessionService.cpp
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
    src/services/Validation.cpp
    src/services/SearchService.cpp
    src/services/DonationManager.cpp
    src/services/RequestManager.cpp
    src/services/MatchingEngine.cpp
    src/services/ReportService.cpp
    src/storage/JsonStorage.cpp
    src/api/ApiServer.cpp
)
set(SOFRALINK_CORE_SOURCES "")
foreach(src IN LISTS SOFRALINK_CORE_CANDIDATES)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${src}")
        list(APPEND SOFRALINK_CORE_SOURCES ${src})
    endif()
endforeach()

add_library(sofralink_core STATIC ${SOFRALINK_CORE_SOURCES})
target_include_directories(sofralink_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_link_libraries(sofralink_core PUBLIC sofralink_deps)

# Member 6's modules are optional until they are merged: main.cpp / ApiServer use these
# flags to wire persistence and the dashboard summary only when the code really exists.
foreach(feature IN ITEMS JSON_STORAGE:src/storage/JsonStorage.cpp REPORT_SERVICE:src/services/ReportService.cpp)
    string(REPLACE ":" ";" feature_parts "${feature}")
    list(GET feature_parts 0 feature_name)
    list(GET feature_parts 1 feature_file)
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${feature_file}")
        target_compile_definitions(sofralink_core PUBLIC SOFRALINK_HAS_${feature_name}=1)
    else()
        target_compile_definitions(sofralink_core PUBLIC SOFRALINK_HAS_${feature_name}=0)
    endif()
endforeach()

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

add_executable(SofraLinkHeaderSmoke tests/header_smoke.cpp)
target_link_libraries(SofraLinkHeaderSmoke PRIVATE sofralink_core)
sofralink_warnings(SofraLinkHeaderSmoke)

# ---------------------------------------------------------------------------
# Tests (CTest). Run:  ctest --test-dir build -C Release --output-on-failure
# Tests use plain assert(); Release builds define NDEBUG which would silently
# turn every assert into a no-op, so assertions are force-enabled for tests.
# ---------------------------------------------------------------------------
enable_testing()

add_test(NAME header_smoke COMMAND SofraLinkHeaderSmoke)

set(SOFRALINK_UNIT_TESTS
    config_tests
    deps_smoke_tests
    validation_tests
    search_service_tests
    donation_manager_tests
    request_manager_tests
    matching_engine_tests
    api_tests
    json_storage_tests
    report_service_tests
    migration_tests
    security_tests
    repository_tests
    auth_service_tests
    auth_api_tests
    web_routes_tests
)
foreach(test_name IN LISTS SOFRALINK_UNIT_TESTS)
    set(test_src "tests/unit/${test_name}.cpp")
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/${test_src}")
        add_executable(${test_name} ${test_src})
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
    endif()
endforeach()
