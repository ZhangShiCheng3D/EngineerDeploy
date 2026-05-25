cmake_minimum_required(VERSION 3.10)

if(MSVC)
    # 强制使用 UTF-8 编码解析源代码
    add_compile_options(/utf-8)
    # 同时解决 C4819 警告
    add_compile_options(/wd4819)
endif()

project(StereoCapture)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 设置 OrbbecSDK 路径
set(OrbbecSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lib")

# 查找 OrbbecSDK
find_package(OrbbecSDK REQUIRED)

# 创建可执行文件
add_executable(stereo_capture stereo_capture.cpp)

# 链接 OrbbecSDK
target_link_libraries(stereo_capture ob::OrbbecSDK)

# 如果是 Windows，复制 DLL 到输出目录
if(WIN32)
    add_custom_command(TARGET stereo_capture POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/../bin"
        $<TARGET_FILE_DIR:stereo_capture>)
endif()
