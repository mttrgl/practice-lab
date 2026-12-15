# ============ server ============
add_executable(tiny_server
    server_main.cpp
    server.cpp
)

target_include_directories(tiny_server PRIVATE ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(tiny_server PRIVATE
    config
    net
    redis
    pthread
    gflags
)