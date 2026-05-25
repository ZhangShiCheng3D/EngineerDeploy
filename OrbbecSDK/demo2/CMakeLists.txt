cmake_minimum_required(VERSION 3.10)
project(VerifyCoord)
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(OrbbecSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lib")
find_package(OrbbecSDK REQUIRED)

add_executable(verify_coord verify_coord.cpp)
target_link_libraries(verify_coord ob::OrbbecSDK)

if(WIN32)
    add_custom_command(TARGET verify_coord POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
        $<TARGET_FILE_DIR:verify_coord>)
endif()
