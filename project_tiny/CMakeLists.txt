cmake_minimum_required(VERSION 3.16.0)
cmake_policy(SET CMP0169 OLD)

set(CMAKE_POLICY_VERSION_MINIMUM 3.16 CACHE STRING "" FORCE)

project(tiny-server)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)

# ============ 系统库 ============
find_package(CURL REQUIRED)
find_package(OpenSSL REQUIRED)

# ============ hiredis ============
find_library(HIREDIS_LIBRARY hiredis REQUIRED)
find_path(HIREDIS_INCLUDE_DIR hiredis/hiredis.h REQUIRED)
add_library(hiredis SHARED IMPORTED)
set_target_properties(hiredis PROPERTIES
    IMPORTED_LOCATION "${HIREDIS_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${HIREDIS_INCLUDE_DIR}"
)

# ============ kcp ============
include(FetchContent)
FetchContent_Declare(kcp
    GIT_REPOSITORY https://github.com/skywind3000/kcp.git
    GIT_TAG master
    GIT_SHALLOW ON
)
FetchContent_GetProperties(kcp)
if(NOT kcp_POPULATED)
    FetchContent_Populate(kcp)
endif()

add_library(kcp STATIC
    ${kcp_SOURCE_DIR}/ikcp.c
)
target_include_directories(kcp PUBLIC ${kcp_SOURCE_DIR})
set_target_properties(kcp PROPERTIES C_STANDARD 11)

# ============ tiny_server ============
add_subdirectory(src)