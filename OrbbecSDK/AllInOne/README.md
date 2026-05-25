# OrbbecAllInOne - Orbbec SDK Object-Oriented Wrapper

A high-level C++ wrapper for Orbbec SDK v2.7.6+ providing a clean, object-oriented API.

## Features

- **Single Header**: Just include `OrbbecAllInOne.h` for all functionality
- **Easy to Use**: Simple factory methods and global helper functions
- **Object-Oriented**: Modern C++ design with smart pointers and RAII
- **Type Safe**: Strongly-typed frame wrappers prevent type errors
- **Multi-Device**: Built-in support for multiple camera management
- **Rich Examples**: 7 detailed examples covering various use cases

## Quick Start

### Single Header - Minimal Code

```cpp
#include <OrbbecAllInOne.h>
USE_OB_ALLINONE

int main() {
    // Method 1: Global helper - one line to start
    auto camera = obOpenCamera();
    camera->setupForRGBD();
    camera->start();
    
    auto frames = camera->waitForFrames();
    auto depth = frames->getDepthFrame();
    float d = depth->getDepthAt(320, 240);  // Get depth at center
    
    camera->stop();
    return 0;
}
```

### Static Factory Methods

```cpp
#include <OrbbecAllInOne.h>
using namespace ob_allinone;

int main() {
    // Create and configure in one line
    auto camera = Camera::createRGBD();      // RGBD configuration
    // or
    auto camera = Camera::createDepthOnly(); // Depth only
    // or
    auto camera = Camera::create();          // Default, then configure manually
    
    camera->start();
    // ... use camera
    camera->stop();
    return 0;
}
```

### Device Management

```cpp
#include <OrbbecAllInOne.h>
USE_OB_ALLINONE

int main() {
    // List all devices
    obPrintDevices();
    
    // Check devices
    if(obHasDevice()) {
        auto camera = obCreateRGBDCamera();
        camera->start();
        // ...
    }
    
    // Open by index
    auto cam1 = obOpenCamera(0);
    auto cam2 = obOpenCamera(1);
    
    // Open by serial number
    auto cam = obOpenCamera("SN12345678");
    
    // Open all devices
    auto cameras = obOpenAllCameras();
    for(auto& cam : cameras) {
        cam->start();
    }
    
    return 0;
}
```

## File Structure

```
AllInOne/
├── OrbbecAllInOne.h          # Main header - includes everything
├── OrbbecTypes.h             # Type definitions and utilities
├── OrbbecFrame.h             # Frame data wrappers
├── OrbbecDevice.h/.cpp       # Device wrapper
├── OrbbecCamera.h/.cpp       # Main camera class
├── OrbbecCameraManager.h/.cpp # Device manager
├── CMakeLists.txt            # Build configuration
├── README.md                 # This document
└── examples/                 # Example programs
    ├── example_single_header.cpp  # Single header demo
    ├── example_basic.cpp          # Basic usage
    ├── example_callback.cpp       # Callback mode
    ├── example_devices.cpp        # Device management
    ├── example_pointcloud.cpp     # Point cloud generation
    ├── example_multidevice.cpp    # Multi-device
    └── example_advanced.cpp       # Advanced configuration
```

## Building

### Prerequisites

- CMake 3.10+
- C++11 compatible compiler
- Orbbec SDK v2.7.6+

### Build Steps

```bash
cd AllInOne
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release
```

### Run Examples

```bash
./bin/example_single_header.exe
./bin/example_basic.exe
./bin/example_callback.exe
# ... etc
```

## API Overview

### Global Helper Functions

| Function | Description |
|----------|-------------|
| `obOpenCamera()` | Open default camera |
| `obOpenCamera(index)` | Open camera by index |
| `obOpenCamera(serial)` | Open camera by serial number |
| `obCreateRGBDCamera()` | Create RGBD configured camera |
| `obCreateDepthCamera(w,h,fps)` | Create depth-only camera |
| `obCreateColorCamera(w,h,fps)` | Create color-only camera |
| `obListDevices()` | List all devices |
| `obPrintDevices()` | Print device list |
| `obHasDevice()` | Check if any device connected |
| `obOpenAllCameras()` | Open all cameras |
| `obSetLogLevel(level)` | Set log level |
| `obGetVersion()` | Get wrapper version |
| `obGetSdkVersion()` | Get SDK version |

### OrbbecCamera Class

| Method | Description |
|--------|-------------|
| `Camera::create()` | Static factory - create default camera |
| `Camera::createRGBD()` | Static factory - create RGBD camera |
| `Camera::createDepthOnly()` | Static factory - create depth camera |
| `Camera::createColorOnly()` | Static factory - create color camera |
| `enableDepthStream(w,h,fps)` | Enable depth stream |
| `enableColorStream(w,h,fps)` | Enable color stream |
| `enableIRStream(w,h,fps)` | Enable IR stream |
| `setAlignMode(mode)` | Set alignment mode |
| `start()` | Start streaming |
| `stop()` | Stop streaming |
| `waitForFrames(timeout)` | Wait for frame set |
| `waitForDepthFrame(timeout)` | Wait for depth frame |
| `waitForColorFrame(timeout)` | Wait for color frame |
| `getCameraParameters()` | Get camera parameters |
| `generatePointCloud(...)` | Generate point cloud |
| `setupForRGBD()` | Quick setup RGBD mode |
| `setupForDepthOnly()` | Quick setup depth mode |
| `setupForColorOnly()` | Quick setup color mode |

### OrbbecDevice Class

| Method | Description |
|--------|-------------|
| `getInfo()` | Get device info |
| `getSupportedSensors()` | Get supported sensors |
| `setLaserPower(power)` | Set laser power |
| `setExposure(exp)` | Set exposure |
| `setAutoExposure(enable)` | Set auto exposure |
| `enableGlobalTimestamp(enable)` | Enable global timestamp |
| `getDepthStreamProfiles()` | Get depth stream profiles |

### Frame Classes

| Class | Description |
|-------|-------------|
| `FrameSet` | Frame set containing multiple frames |
| `DepthFrame` | Depth frame with `getDepthAt(x,y)` |
| `ColorFrame` | Color frame |
| `IRFrame` | IR frame |

## Examples

### example_single_header
Demonstrates single header usage with global helper functions.

### example_basic
Basic synchronous frame capture.

### example_callback
Asynchronous frame capture using callbacks.

### example_devices
Device enumeration and properties.

### example_pointcloud
Point cloud generation and saving to PLY file.

### example_multidevice
Using multiple cameras simultaneously.

### example_advanced
Advanced configuration including IMU and properties.

## Usage Macros

```cpp
// Simplify namespace
USE_OB_ALLINONE

// Or manually:
using namespace ob_allinone;

// Simplified main with exception handling
OB_MAIN {
    auto camera = Camera::createRGBD();
    camera->start();
    // ... your code
    return 0;
} OB_CATCH
```

## Notes

1. **Exception Handling**: Operations may throw `OrbbecException`, wrap with try-catch
2. **Resource Management**: RAII pattern ensures automatic cleanup
3. **Thread Safety**: Callbacks run in separate threads, use locks for shared data
4. **Multi-Device**: Use USB 3.0 for sufficient bandwidth with multiple cameras

## License

MIT License - Same as Orbbec SDK
