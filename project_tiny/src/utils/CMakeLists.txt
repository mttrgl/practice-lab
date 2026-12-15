# ============ utils ============
add_library(utils STATIC
    scoped_fd.cpp
)
target_include_directories(utils PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)