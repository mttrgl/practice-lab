# ============ http (libcurl 封装) ============
add_library(http STATIC
    http_client.cpp
)
target_include_directories(http PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(http PUBLIC
    CURL::libcurl
    OpenSSL::SSL
    OpenSSL::Crypto
)

# ============ base64 test ============
option(TINY_BUILD_TESTS "Build unit tests" OFF)
if(TINY_BUILD_TESTS)
    find_package(GTest)
    if(GTest_FOUND)
        add_executable(base64_test base64_test.cpp)
        target_link_libraries(base64_test PRIVATE GTest::gtest GTest::gtest_main)
        target_include_directories(base64_test PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/..)
        add_test(NAME base64_test COMMAND base64_test)
    else()
        message(STATUS "GTest not found, skip base64 test")
    endif()
endif()