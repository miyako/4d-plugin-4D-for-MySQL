cmake_minimum_required(VERSION 3.20)

set(PLUGIN_NAME "mysql" CACHE STRING "Plugin name")

project(${PLUGIN_NAME} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_C_STANDARD 17)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# VERSION drives the bundle version accepted by the generated pipeline.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/../VERSION" PLUGIN_VERSION)
string(STRIP "${PLUGIN_VERSION}" PLUGIN_VERSION)
if(NOT PLUGIN_VERSION MATCHES "^(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)\\.(0|[1-9][0-9]*)$")
    message(FATAL_ERROR "VERSION must be a numeric semantic version")
endif()

set(SDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../4D-Plugin-SDK/4D Plugin API")
set(CONNECTOR_C_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../mariadb-connector-c-src")

# ---------------------------------------------------------------------------
# Options
# ---------------------------------------------------------------------------
# MariaDB Connector/C (LGPL-2.1-or-later), zlib and, on macOS, OpenSSL are
# linked statically into the single Mach-O / 4DX: the release uses the
# canonical pipeline's static dependency profile (docs/licensing.md).
if(WIN32)
    set(_default_tls "SCHANNEL")
else()
    set(_default_tls "OPENSSL")
endif()
set(MYSQL_TLS_BACKEND "${_default_tls}" CACHE STRING "Connector/C TLS backend: SCHANNEL (Windows), OPENSSL, or OFF")

# macOS release builds must use the pinned, bundled OpenSSL. On other hosts
# (native tests) the system OpenSSL may be used instead.
if(APPLE)
    set(_default_bundled_openssl ON)
else()
    set(_default_bundled_openssl OFF)
endif()
option(MYSQL_BUNDLED_OPENSSL "Build the pinned OpenSSL as static libraries at configure time" ${_default_bundled_openssl})
if(APPLE AND MYSQL_TLS_BACKEND STREQUAL "OPENSSL" AND NOT MYSQL_BUNDLED_OPENSSL)
    message(FATAL_ERROR "macOS builds must use the bundled OpenSSL (MYSQL_BUNDLED_OPENSSL=ON)")
endif()

option(MYSQL_BUILD_NATIVE_TESTS "Build the SDK-independent native test executable" ON)

# ---------------------------------------------------------------------------
# Static CRT on Windows: set before add_subdirectory so Connector/C matches.
# ---------------------------------------------------------------------------
if(WIN32)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" CACHE STRING "" FORCE)
    set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
endif()

# ---------------------------------------------------------------------------
# MariaDB Connector/C (pinned submodule)
# ---------------------------------------------------------------------------
# Minimal client: no curl, no unit tests, no iconv, bundled zlib. All
# authentication plugins that are kept are compiled into the client library, so no
# separate client-plugin modules are shipped or loaded from disk.
set(WITH_UNIT_TESTS OFF CACHE BOOL "" FORCE)
set(WITH_CURL OFF CACHE BOOL "" FORCE)
set(WITH_ICONV OFF CACHE BOOL "" FORCE)
set(WITH_EXTERNAL_ZLIB OFF CACHE BOOL "" FORCE)
set(WITH_DYNCOL OFF CACHE BOOL "" FORCE)
set(WITH_MYSQLCOMPAT OFF CACHE BOOL "" FORCE)
set(WITH_SSL "${MYSQL_TLS_BACKEND}" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_CACHING_SHA2_PASSWORD "STATIC" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_SHA256_PASSWORD "STATIC" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_CLIENT_ED25519 "STATIC" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_PARSEC "STATIC" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_DIALOG "OFF" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_MYSQL_CLEAR_PASSWORD "OFF" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_MYSQL_OLD_PASSWORD "OFF" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_AUTH_GSSAPI_CLIENT "OFF" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_REMOTE_IO "OFF" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_REPLICATION "OFF" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_ZSTD "OFF" CACHE STRING "" FORCE)
# Windows-only transports: Connector/C accepts only STATIC or DYNAMIC for
# them, and DYNAMIC would ship a separate DLL. They are compiled in but never
# used: the backend forces MYSQL_PROTOCOL_TCP.
set(CLIENT_PLUGIN_PVIO_NPIPE "STATIC" CACHE STRING "" FORCE)
set(CLIENT_PLUGIN_PVIO_SHMEM "STATIC" CACHE STRING "" FORCE)

if(MYSQL_TLS_BACKEND STREQUAL "OPENSSL" AND MYSQL_BUNDLED_OPENSSL)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BundledOpenSSL.cmake")
endif()

# Built as a subproject, Connector/C skips its own MSVC setup (IF(NOT
# IS_SUBPROJECT) in its CMakeLists): it no longer defines WIN32_LEAN_AND_MEAN
# and NOGDI, so <windows.h> drags in winsock.h and clashes with winsock2.h
# (parsec.c), and it no longer rewrites /MD to /MT. The static CRT comes from
# CMAKE_MSVC_RUNTIME_LIBRARY above; the two definitions are added here for
# Connector/C's directories only, then removed so they do not reach the
# plugin's own sources.
if(MSVC)
    get_directory_property(_fdm_saved_definitions COMPILE_DEFINITIONS)
    add_compile_definitions(WIN32_LEAN_AND_MEAN NOGDI)
endif()
add_subdirectory("${CONNECTOR_C_DIR}" "${CMAKE_BINARY_DIR}/mariadb-connector-c" EXCLUDE_FROM_ALL)
if(MSVC)
    set_directory_properties(PROPERTIES COMPILE_DEFINITIONS "${_fdm_saved_definitions}")
endif()

# The static client library; libmariadb (the shared one) is never built.
set(CONNECTOR_TARGET mariadbclient)
if(NOT TARGET ${CONNECTOR_TARGET})
    message(FATAL_ERROR "Connector/C did not define the ${CONNECTOR_TARGET} target")
endif()

set(CONNECTOR_INCLUDE_DIRS
    "${CONNECTOR_C_DIR}/include"
    "${CMAKE_BINARY_DIR}/mariadb-connector-c/include")

# ---------------------------------------------------------------------------
# SDK-independent core (compatibility, core, backend layers)
# ---------------------------------------------------------------------------
add_library(fdm_core STATIC
    compatibility/unicode.cpp
    compatibility/placeholder_lexer.cpp
    compatibility/value_conversion.cpp
    compatibility/picture_codec.cpp
    core/server_address.cpp
    core/parameter_store.cpp
    core/engine.cpp
    backend/mariadb_client.cpp)
target_include_directories(fdm_core PRIVATE ${CONNECTOR_INCLUDE_DIRS})
target_link_libraries(fdm_core PUBLIC ${CONNECTOR_TARGET})
add_dependencies(fdm_core ${CONNECTOR_TARGET})
if(APPLE)
    set_target_properties(fdm_core PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN ON)
endif()

if(MYSQL_BUILD_NATIVE_TESTS)
    add_executable(fdm_native_tests
        tests/native/test_main.cpp
        tests/native/test_unicode.cpp
        tests/native/test_lexer.cpp
        tests/native/test_conversion.cpp
        tests/native/test_picture_codec.cpp
        tests/native/test_server_address.cpp
        tests/native/test_live.cpp)
    target_link_libraries(fdm_native_tests PRIVATE fdm_core)
    target_compile_definitions(fdm_native_tests PRIVATE FDM_FIXTURES_DIR="${CMAKE_CURRENT_SOURCE_DIR}/tests/fixtures")
    if(WIN32)
        target_compile_options(fdm_native_tests PRIVATE /utf-8)
    endif()
    # Live tests are skipped unless FDM_TEST_SERVER is set in the environment.
    enable_testing()
    add_test(NAME fdm_native_tests COMMAND fdm_native_tests)
endif()

# ---------------------------------------------------------------------------
# 4D plugin (macOS bundle / Windows .4DX)
# ---------------------------------------------------------------------------
if(NOT APPLE AND NOT WIN32)
    return()
endif()

set(PLUGIN_SOURCES
    ${PLUGIN_NAME}-4dplugin.cpp
    "${SDK_DIR}/4DPluginAPI.c")
set(PLUGIN_HEADERS
    ${PLUGIN_NAME}-4dplugin.h
    "${SDK_DIR}/4DPluginAPI.h"
    "${SDK_DIR}/EntryPoints.h"
    "${SDK_DIR}/PublicTypes.h"
    "${SDK_DIR}/PrivateTypes.h"
    "${SDK_DIR}/Flags.h")
set(PLUGIN_RESOURCES manifest.json constants.xlf)

if(APPLE)
    add_library(${PLUGIN_NAME} MODULE ${PLUGIN_SOURCES} ${PLUGIN_HEADERS} ${PLUGIN_RESOURCES})
    set_target_properties(${PLUGIN_NAME} PROPERTIES
        BUNDLE TRUE
        BUNDLE_EXTENSION "bundle"
        MACOSX_BUNDLE_INFO_PLIST "${CMAKE_CURRENT_SOURCE_DIR}/Info.plist.in"
        MACOSX_BUNDLE_GUI_IDENTIFIER "com.4d.${PLUGIN_NAME}"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PLUGIN_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PLUGIN_VERSION}"
        LIBRARY_OUTPUT_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/${PLUGIN_NAME}-test/Plugins"
        LIBRARY_OUTPUT_DIRECTORY_DEBUG "${CMAKE_CURRENT_SOURCE_DIR}/${PLUGIN_NAME}-test/Plugins"
        LIBRARY_OUTPUT_DIRECTORY_RELEASE "${CMAKE_CURRENT_SOURCE_DIR}/${PLUGIN_NAME}-test/Plugins")
    set_source_files_properties(${PLUGIN_RESOURCES} PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    find_library(COREGRAPHICS_FRAMEWORK CoreGraphics REQUIRED)
    target_link_libraries(${PLUGIN_NAME} PRIVATE ${COREGRAPHICS_FRAMEWORK})
    set_source_files_properties("${SDK_DIR}/4DPluginAPI.c" PROPERTIES COMPILE_FLAGS "-Wno-int-conversion -Wno-multichar")
    # Export only the 4D entry point (pitfall 39).
    target_link_options(${PLUGIN_NAME} PRIVATE "LINKER:-exported_symbol,_FourDPackex")


elseif(WIN32)
    add_library(${PLUGIN_NAME} SHARED ${PLUGIN_SOURCES} ${PLUGIN_HEADERS})
    set_target_properties(${PLUGIN_NAME} PROPERTIES
        SUFFIX ".4DX"
        LINK_FLAGS "/DEF:\"${SDK_DIR}/4DPluginAPI.def\"")
    set_property(TARGET ${PLUGIN_NAME} PROPERTY MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_options(${PLUGIN_NAME} PRIVATE /utf-8)
    target_compile_options(fdm_core PRIVATE /utf-8)

    set(PLUGIN_OUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/${PLUGIN_NAME}-test/Plugins/${PLUGIN_NAME}/Contents/Windows64")
    set(RESOURCE_OUT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/${PLUGIN_NAME}-test/Plugins/${PLUGIN_NAME}/Contents/Resources")
    set_target_properties(${PLUGIN_NAME} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${PLUGIN_OUT_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_DEBUG "${PLUGIN_OUT_DIR}"
        RUNTIME_OUTPUT_DIRECTORY_RELEASE "${PLUGIN_OUT_DIR}")
    add_custom_command(TARGET ${PLUGIN_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${RESOURCE_OUT_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${CMAKE_CURRENT_SOURCE_DIR}/manifest.json"
            "${CMAKE_CURRENT_SOURCE_DIR}/constants.xlf" "${RESOURCE_OUT_DIR}"
        COMMENT "Copying manifest.json and constants.xlf to Resources")
    # Connector/C with Schannel needs only these system DLLs (all on the
    # pipeline's allowlist).
    target_link_libraries(${PLUGIN_NAME} PRIVATE ws2_32 shlwapi secur32 crypt32 bcrypt ncrypt advapi32)

endif()

target_include_directories(${PLUGIN_NAME} PRIVATE "${SDK_DIR}")
target_link_libraries(${PLUGIN_NAME} PRIVATE fdm_core)
set_source_files_properties("${SDK_DIR}/4DPluginAPI.c" PROPERTIES LANGUAGE CXX)
target_compile_definitions(${PLUGIN_NAME} PRIVATE UNICODE _UNICODE)
