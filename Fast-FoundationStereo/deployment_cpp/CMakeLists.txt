cmake_minimum_required(VERSION 3.16)
project(FastFoundationStereoCPP VERSION 1.0.0 LANGUAGES CXX CUDA)

set(CMAKE_CXX_STANDARD 14)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Options
option(USE_FP16 "Use FP16 precision by default" ON)
option(BUILD_SHARED_LIBS "Build shared libraries" OFF)

# Find packages
find_package(CUDA REQUIRED)
find_package(OpenCV REQUIRED)

# TensorRT paths (can be overridden via command line)
set(TENSORRT_ROOT "${CUDA_TOOLKIT_ROOT_DIR}" CACHE PATH "Path to TensorRT installation")

# Platform detection
if(WIN32)
    set(TENSORRT_LIB_DIR "${TENSORRT_ROOT}/lib")
    set(TENSORRT_INCLUDE_DIR "${TENSORRT_ROOT}/include")
else()
    set(TENSORRT_LIB_DIR "${TENSORRT_ROOT}/lib")
    set(TENSORRT_INCLUDE_DIR "${TENSORRT_ROOT}/include")
endif()

# Find TensorRT libraries
find_library(TENSORRT_NVINFER nvinfer 
    PATHS ${TENSORRT_LIB_DIR}
    PATH_SUFFIXES lib lib64
)
find_library(TENSORRT_NVINFER_PLUGIN nvinfer_plugin 
    PATHS ${TENSORRT_LIB_DIR}
    PATH_SUFFIXES lib lib64
)
find_library(TENSORRT_NVONNXPARSER nvonnxparser 
    PATHS ${TENSORRT_LIB_DIR}
    PATH_SUFFIXES lib lib64
)

if(NOT TENSORRT_NVINFER)
    message(FATAL_ERROR "TensorRT library not found. Set TENSORRT_ROOT to your TensorRT installation.")
endif()

message(STATUS "Found TensorRT: ${TENSORRT_NVINFER}")
message(STATUS "CUDA version: ${CUDA_VERSION}")
message(STATUS "OpenCV version: ${OpenCV_VERSION}")

# Include directories
include_directories(
    ${CMAKE_CURRENT_SOURCE_DIR}/include
    ${CUDA_INCLUDE_DIRS}
    ${TENSORRT_INCLUDE_DIR}
    ${OpenCV_INCLUDE_DIRS}
)

# Compiler flags
if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} -O3 -Wall -Wextra")
    set(CMAKE_CXX_FLAGS_RELEASE "${CMAKE_CXX_FLAGS_RELEASE} -march=native")
elseif(MSVC)
    set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} /O2 /W3")
endif()

# CUDA flags
set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -O3")
if(USE_FP16)
    set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -arch=sm_70")
else()
    set(CMAKE_CUDA_FLAGS "${CMAKE_CUDA_FLAGS} -arch=sm_60")
endif()

set(CMAKE_CUDA_STANDARD 14)
set(CMAKE_CUDA_STANDARD_REQUIRED ON)

# Source files
set(CUDA_SOURCES
    src/gwc_volume.cu
)

set(CPP_SOURCES
    src/ff_stereo_engine.cpp
    src/main.cpp
)

# Create executable
add_executable(ff_stereo_inference 
    ${CPP_SOURCES}
    ${CUDA_SOURCES}
)

# Set CUDA architecture properties
set_target_properties(ff_stereo_inference PROPERTIES
    CUDA_SEPARABLE_COMPILATION ON
    CUDA_ARCHITECTURES "60;70;75;80;86"
)

# Link libraries
target_link_libraries(ff_stereo_inference
    ${TENSORRT_NVINFER}
    ${TENSORRT_NVINFER_PLUGIN}
    ${TENSORRT_NVONNXPARSER}
    ${CUDA_LIBRARIES}
    ${CUDA_CUDART_LIBRARY}
    ${OpenCV_LIBS}
)

# Windows-specific settings
if(WIN32)
    target_link_libraries(ff_stereo_inference
        cudart
        cublas
        cufft
    )
endif()

# Install targets
install(TARGETS ff_stereo_inference
    RUNTIME DESTINATION bin
    LIBRARY DESTINATION lib
    ARCHIVE DESTINATION lib
)

install(DIRECTORY include/
    DESTINATION include
    FILES_MATCHING PATTERN "*.h" PATTERN "*.hpp" PATTERN "*.cuh"
)

# Print configuration summary
message(STATUS "")
message(STATUS "========== Configuration Summary ==========")
message(STATUS "Project: ${PROJECT_NAME} ${PROJECT_VERSION}")
message(STATUS "Build type: ${CMAKE_BUILD_TYPE}")
message(STATUS "FP16 support: ${USE_FP16}")
message(STATUS "TensorRT: ${TENSORRT_ROOT}")
message(STATUS "CUDA: ${CUDA_TOOLKIT_ROOT_DIR}")
message(STATUS "OpenCV: ${OpenCV_DIR}")
message(STATUS "=========================================")
message(STATUS "")
