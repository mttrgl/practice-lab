# ============ redis (hiredis 封装) ============
add_library(redis STATIC
    redis_client.cpp
)
target_include_directories(redis PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(redis PUBLIC hiredis)