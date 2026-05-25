cmake_minimum_required(VERSION 3.16)
project(ModelDeploy VERSION 1.0.0 LANGUAGES CXX CUDA)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Options
option(USE_FP16 "Use FP16 precision by default" ON)

# Find packages
set(CUDA_TOOLKIT_ROOT_DIR "C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.2" CACHE PATH "CUDA Toolkit root")
find_package(CUDA REQUIRED)

# OpenCV path hint (common Windows location)
if(NOT OpenCV_DIR AND EXISTS "D:/opencv/build/OpenCVConfig.cmake")
    set(OpenCV_DIR "D:/opencv/build" CACHE PATH "OpenCV directory")
endif()
find_package(OpenCV REQUIRED)

# OrbbecSDK (relative path)
set(OrbbecSDK_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../OrbbecSDK/lib" CACHE PATH "Path to OrbbecSDK CMake config")
find_package(OrbbecSDK REQUIRED)

# PCL for GUI point cloud visualization (optional)
set(PCL_ROOT "D:/PCL 1.14.0" CACHE PATH "Path to PCL installation")
if(EXISTS "${PCL_ROOT}/cmake/PCLConfig.cmake")
    set(PCL_DIR "${PCL_ROOT}/cmake")
    find_package(PCL 1.14 REQUIRED COMPONENTS common filters io visualization)
    message(STATUS "Found PCL: ${PCL_VERSION}")
    add_definitions(-DHAS_PCL)
endif()

# TensorRT paths
set(TENSORRT_ROOT "D:/TensorRT-10.15.1.29" CACHE PATH "Path to TensorRT installation")
set(TENSORRT_LIB_DIR "${TENSORRT_ROOT}/lib")
set(TENSORRT_INCLUDE_DIR "${TENSORRT_ROOT}/include")

find_library(TENSORRT_NVINFER nvinfer_10 nvinfer
    PATHS ${TENSORRT_LIB_DIR}
    PATH_SUFFIXES lib lib64
)
find_library(TENSORRT_NVINFER_PLUGIN nvinfer_plugin_10 nvinfer_plugin
    PATHS ${TENSORRT_LIB_DIR}
    PATH_SUFFIXES lib lib64
)
find_library(TENSORRT_NVONNXPARSER nvonnxparser_10 nvonnxparser
    PATHS ${TENSORRT_LIB_DIR}
    PATH_SUFFIXES lib lib64
)

if(NOT TENSORRT_NVINFER)
    message(FATAL_ERROR "TensorRT library not found. Set TENSORRT_ROOT to your TensorRT installation.")
endif()

message(STATUS "Found TensorRT: ${TENSORRT_NVINFER}")
message(STATUS "CUDA version: ${CUDA_VERSION}")
message(STATUS "OpenCV version: ${OpenCV_VERSION}")

# Fast-FoundationStereo deployment_cpp paths
set(FF_STEREO_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../Fast-FoundationStereo/deployment_cpp")

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${FF_STEREO_ROOT}/include
    ${CUDA_INCLUDE_DIRS}
    ${TENSORRT_INCLUDE_DIR}
    ${OpenCV_INCLUDE_DIRS}
)

# Include OrbbecSDK as system to suppress warnings from 3rd-party headers
include_directories(SYSTEM ${OrbbecSDK_INCLUDE_DIRS})

# PCL includes (system to suppress Eigen/VTK warnings)
if(DEFINED PCL_INCLUDE_DIRS)
    include_directories(SYSTEM ${PCL_INCLUDE_DIRS})
endif()

# Compiler flags (use per-config flags to support multi-config generators)
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -Wall -Wextra")
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -O3")
    set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO} -O3")
    set(CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_CXX_FLAGS_MINSIZEREL} -O3")
elseif(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /W3")
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} /O2")
    set(CMAKE_CXX_FLAGS_RELWITHDEBINFO "${CMAKE_CXX_FLAGS_RELWITHDEBINFO} /O2")
    set(CMAKE_CXX_FLAGS_MINSIZEREL "${CMAKE_CXX_FLAGS_MINSIZEREL} /O2")
endif()

# CUDA flags (use per-config flags to support multi-config generators)
set(CMAKE_CUDA_FLAGS_RELEASE "${CMAKE_CUDA_FLAGS_RELEASE} -O3")
set(CMAKE_CUDA_FLAGS_RELWITHDEBINFO "${CMAKE_CUDA_FLAGS_RELWITHDEBINFO} -O3")
set(CMAKE_CUDA_FLAGS_MINSIZEREL "${CMAKE_CUDA_FLAGS_MINSIZEREL} -O3")
if(USE_FP16)
    set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -arch=sm_80")
else()
    set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -arch=sm_75")
endif()

set(CMAKE_CUDA_STANDARD 14)
set(CMAKE_CUDA_STANDARD_REQUIRED ON)

# Source files
set(CUDA_SOURCES
    ${FF_STEREO_ROOT}/src/gwc_volume.cu
)

set(CPP_SOURCES
    ${FF_STEREO_ROOT}/src/ff_stereo_engine.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/stereo_camera.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pointcloud_utils.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/gui_viewer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/pcl_cloud_viewer.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp
)

# Create executable
add_executable(model_deploy 
    ${CPP_SOURCES}
    ${CUDA_SOURCES}
)

# Set CUDA architecture properties
set_target_properties(model_deploy PROPERTIES
    CUDA_SEPARABLE_COMPILATION ON
    CUDA_ARCHITECTURES "75;80;86;90;100"
)

# Link libraries
target_link_libraries(model_deploy
    ${TENSORRT_NVINFER}
    ${TENSORRT_NVINFER_PLUGIN}
    ${TENSORRT_NVONNXPARSER}
    ${CUDA_LIBRARIES}
    ${CUDA_CUDART_LIBRARY}
    ${OpenCV_LIBS}
    ob::OrbbecSDK
)

# PCL libraries for GUI
if(DEFINED PCL_LIBRARIES)
    target_link_libraries(model_deploy ${PCL_LIBRARIES})
endif()

# Windows-specific settings
if(WIN32)
    target_link_libraries(model_deploy
        ${CUDA_CUDART_LIBRARY}
        ${CUDA_CUBLAS_LIBRARIES}
        ${CUDA_CUFFT_LIBRARIES}
    )
    
    # Copy OrbbecSDK DLLs to output directory after build
    add_custom_command(TARGET model_deploy POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/../OrbbecSDK/bin"
        $<TARGET_FILE_DIR:model_deploy>)

    # Copy PCL DLLs if available
    if(DEFINED PCL_ROOT AND EXISTS "${PCL_ROOT}/bin")
        add_custom_command(TARGET model_deploy POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/bin/pcl_common.dll"
            "$<TARGET_FILE_DIR:model_deploy>/pcl_common.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/bin/pcl_filters.dll"
            "$<TARGET_FILE_DIR:model_deploy>/pcl_filters.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/bin/pcl_visualization.dll"
            "$<TARGET_FILE_DIR:model_deploy>/pcl_visualization.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/bin/pcl_io.dll"
            "$<TARGET_FILE_DIR:model_deploy>/pcl_io.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/bin/pcl_search.dll"
            "$<TARGET_FILE_DIR:model_deploy>/pcl_search.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/bin/pcl_kdtree.dll"
            "$<TARGET_FILE_DIR:model_deploy>/pcl_kdtree.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/bin/pcl_octree.dll"
            "$<TARGET_FILE_DIR:model_deploy>/pcl_octree.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/bin/pcl_sample_consensus.dll"
            "$<TARGET_FILE_DIR:model_deploy>/pcl_sample_consensus.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${PCL_ROOT}/3rdParty/VTK/bin"
            "$<TARGET_FILE_DIR:model_deploy>"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/3rdParty/FLANN/bin/flann_cpp.dll"
            "$<TARGET_FILE_DIR:model_deploy>/flann_cpp.dll"
            COMMAND ${CMAKE_COMMAND} -E copy_if_different
            "${PCL_ROOT}/3rdParty/FLANN/bin/flann.dll"
            "$<TARGET_FILE_DIR:model_deploy>/flann.dll")
    endif()
endif()

# Calibration diagnostic tool
add_executable(calib_dump ${CMAKE_CURRENT_SOURCE_DIR}/src/calib_dump.cpp)
target_link_libraries(calib_dump ob::OrbbecSDK)
if(WIN32)
    add_custom_command(TARGET calib_dump POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/../OrbbecSDK/bin"
        $<TARGET_FILE_DIR:calib_dump>)
endif()

# Install targets
install(TARGETS model_deploy
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

message(STATUS "")
message(STATUS "========== Configuration Summary ==========")
message(STATUS "Project: ${PROJECT_NAME} ${PROJECT_VERSION}")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "FP16 support: ${USE_FP16}")
message(STATUS "TensorRT: ${TENSORRT_ROOT}")
message(STATUS "CUDA: ${CUDA_TOOLKIT_ROOT_DIR}")
message(STATUS "OpenCV: ${OpenCV_DIR}")
message(STATUS "OrbbecSDK: ${OrbbecSDK_DIR}")
message(STATUS "=========================================")
message(STATUS "")
