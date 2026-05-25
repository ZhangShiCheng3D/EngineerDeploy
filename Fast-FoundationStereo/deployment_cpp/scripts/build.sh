#!/bin/bash
# Build script for Linux

set -e

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_DIR="$(dirname "$SCRIPT_DIR")"
BUILD_DIR="$PROJECT_DIR/build"

# Default values
BUILD_TYPE="Release"
TENSORRT_ROOT="${TENSORRT_ROOT:-/usr/local/tensorrt}"
CUDA_ROOT="${CUDA_ROOT:-/usr/local/cuda}"

# Parse arguments
while [[ $# -gt 0 ]]; do
    case $1 in
        --debug)
            BUILD_TYPE="Debug"
            shift
            ;;
        --tensorrt)
            TENSORRT_ROOT="$2"
            shift 2
            ;;
        --cuda)
            CUDA_ROOT="$2"
            shift 2
            ;;
        --clean)
            echo "Cleaning build directory..."
            rm -rf "$BUILD_DIR"
            shift
            ;;
        *)
            echo "Unknown option: $1"
            exit 1
            ;;
    esac
done

echo "========================================"
echo "Building Fast-FoundationStereo C++"
echo "========================================"
echo "Build type: $BUILD_TYPE"
echo "TensorRT: $TENSORRT_ROOT"
echo "CUDA: $CUDA_ROOT"
echo "========================================"
echo

# Create build directory
mkdir -p "$BUILD_DIR"
cd "$BUILD_DIR"

# Configure
echo "Configuring with CMake..."
cmake .. \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DTENSORRT_ROOT="$TENSORRT_ROOT" \
    -DCUDA_TOOLKIT_ROOT_DIR="$CUDA_ROOT" \
    -DCMAKE_CUDA_COMPILER="$CUDA_ROOT/bin/nvcc"

# Build
echo
echo "Building..."
make -j$(nproc)

echo
echo "========================================"
echo "Build completed successfully!"
echo "Binary location: $BUILD_DIR/ff_stereo_inference"
echo "========================================"
