cmake_minimum_required(VERSION 3.21)
project(cams_demo VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)

find_package(Qt6 REQUIRED COMPONENTS Core Widgets Concurrent Network)
qt_standard_project_setup()

# FindOpenSSL in CMake < 3.29 does not search lib/VC/x64/MD, where current Win64 OpenSSL
# installers put the import libraries. Point it there; both configurations use the same DLL.
file(TO_CMAKE_PATH "$ENV{OPENSSL_ROOT_DIR}" CAMS_OPENSSL_ROOT)
set(CAMS_OPENSSL_IMPORT_LIB "${CAMS_OPENSSL_ROOT}/lib/VC/x64/MD/libcrypto.lib")
if(MSVC AND EXISTS "${CAMS_OPENSSL_IMPORT_LIB}")
    set(LIB_EAY_RELEASE "${CAMS_OPENSSL_IMPORT_LIB}" CACHE FILEPATH "OpenSSL libcrypto import library")
    set(LIB_EAY_DEBUG "${CAMS_OPENSSL_IMPORT_LIB}" CACHE FILEPATH "OpenSSL libcrypto import library")
endif()
find_package(OpenSSL 3 REQUIRED COMPONENTS Crypto)

if(MSVC)
    add_compile_options(/permissive- /utf-8 /W4 /EHsc)
endif()
add_compile_definitions(UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

file(TO_CMAKE_PATH "$ENV{OPENSSL_ROOT_DIR}/bin/libcrypto-3-x64.dll" CAMS_LIBCRYPTO_DLL)
if(NOT EXISTS "${CAMS_LIBCRYPTO_DLL}")
    message(FATAL_ERROR "libcrypto DLL not found: ${CAMS_LIBCRYPTO_DLL}")
endif()

# Copies libcrypto-3-x64.dll next to an executable after each build.
function(cams_copy_libcrypto target)
    add_custom_command(TARGET ${target} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${CAMS_LIBCRYPTO_DLL}" "$<TARGET_FILE_DIR:${target}>"
        VERBATIM)
endfunction()

enable_testing()

add_subdirectory(libs/cams_core)
add_subdirectory(tools/cams_cardtool)
add_subdirectory(tools/cams_station_cli)
add_subdirectory(apps/cams_datacenter)
add_subdirectory(apps/cams_station)
add_subdirectory(tests)
