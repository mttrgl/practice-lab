# ============ client ============
add_executable(tiny_client
    client_main.cpp
    client.cpp
)

target_include_directories(tiny_client PRIVATE ${CMAKE_SOURCE_DIR}/src)

target_link_libraries(tiny_client PRIVATE
    config
    net
    pthread
    gflags
)