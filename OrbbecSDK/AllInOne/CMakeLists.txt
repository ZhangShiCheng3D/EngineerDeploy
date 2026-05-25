# Copyright (c) Orbbec Inc. All Rights Reserved.
# Licensed under the MIT License.

# Orbbec SDK All-in-One Wrapper CMake 配置
cmake_minimum_required(VERSION 3.10)

project(OrbbecAllInOne VERSION 1.0.0 LANGUAGES CXX)

# C++ 标准
set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 选项
option(BUILD_EXAMPLES "Build example programs" ON)
option(BUILD_SHARED_LIBS "Build shared libraries" ON)

# 查找 Orbbec SDK
if(NOT OrbbecSDK_DIR)
    # 如果在 SDK 目录中构建，使用相对路径
    if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/../lib/OrbbecSDKConfig.cmake")
        set(OrbbecSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../lib")
    else()
        message(FATAL_ERROR "OrbbecSDK_DIR not set. Please set it to the path containing OrbbecSDKConfig.cmake")
    endif()
endif()

find_package(OrbbecSDK REQUIRED)

# 源文件
set(ALLINONE_SOURCES
    OrbbecDevice.cpp
    OrbbecCamera.cpp
    OrbbecCameraManager.cpp
)

set(ALLINONE_HEADERS
    OrbbecTypes.h
    OrbbecFrame.h
    OrbbecDevice.h
    OrbbecCamera.h
    OrbbecCameraManager.h
)

# 创建库
if(BUILD_SHARED_LIBS)
    add_library(OrbbecAllInOne SHARED ${ALLINONE_SOURCES})
    target_compile_definitions(OrbbecAllInOne PRIVATE ORBBEC_ALLINONE_EXPORTS)
else()
    add_library(OrbbecAllInOne STATIC ${ALLINONE_SOURCES})
endif()

# 设置头文件路径
target_include_directories(OrbbecAllInOne
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
        $<INSTALL_INTERFACE:include>
    PRIVATE
        ${OrbbecSDK_INCLUDE_DIRS}
)

# 链接 Orbbec SDK
target_link_libraries(OrbbecAllInOne
    PUBLIC
        ob::OrbbecSDK
)

# 设置目标属性
set_target_properties(OrbbecAllInOne PROPERTIES
    VERSION ${PROJECT_VERSION}
    SOVERSION ${PROJECT_VERSION_MAJOR}
    OUTPUT_NAME "OrbbecAllInOne"
)

# Windows: 复制 DLL
if(WIN32)
    add_custom_command(TARGET OrbbecAllInOne POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
            $<TARGET_FILE:ob::OrbbecSDK>
            $<TARGET_FILE_DIR:OrbbecAllInOne>
    )
endif()

# 安装
include(GNUInstallDirs)

install(TARGETS OrbbecAllInOne
    EXPORT OrbbecAllInOneTargets
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR}
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR}
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR}
)

install(FILES ${ALLINONE_HEADERS}
    DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/OrbbecAllInOne
)

# 导出配置
install(EXPORT OrbbecAllInOneTargets
    FILE OrbbecAllInOneTargets.cmake
    NAMESPACE OrbbecAllInOne::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/OrbbecAllInOne
)

# 示例
if(BUILD_EXAMPLES)
    add_subdirectory(examples)
endif()

# 打印配置信息
message(STATUS "")
message(STATUS "OrbbecAllInOne Configuration:")
message(STATUS "  Version: ${PROJECT_VERSION}")
message(STATUS "  Build shared libs: ${BUILD_SHARED_LIBS}")
message(STATUS "  Build examples: ${BUILD_EXAMPLES}")
message(STATUS "  OrbbecSDK_DIR: ${OrbbecSDK_DIR}")
message(STATUS "")
