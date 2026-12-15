# ============ config ============
add_library(config STATIC
    config.cpp
)

target_include_directories(config PUBLIC ${CMAKE_SOURCE_DIR}/src)