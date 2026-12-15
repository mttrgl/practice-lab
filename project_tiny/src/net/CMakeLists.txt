# ============ net (KCP + UDP socket + endpoint) ============
add_library(net STATIC
    socket.cpp
    session.cpp
)
target_include_directories(net PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(net PUBLIC kcp utils)