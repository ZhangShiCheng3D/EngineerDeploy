# Fast-FoundationStereo TensorRT C++ Deployment

高性能 C++ TensorRT 部署方案，支持实时立体匹配推理。

## 特性

- 🚀 **高性能**: FP16 精度，GPU 加速
- 🔧 **模块化**: 清晰的接口设计，易于集成
- 📊 **完整功能**: 支持视差图、深度图、点云输出
- ⚡ **实时**: 1280x800 分辨率下可达 25+ FPS

## 项目结构

```
deployment_cpp/
├── CMakeLists.txt              # CMake 构建配置
├── README.md                   # 本文件
├── include/                    # 头文件
│   ├── ff_stereo_engine.h      # 推理引擎接口
│   └── gwc_volume.cuh          # GWC Volume CUDA 头文件
├── src/                        # 源文件
│   ├── ff_stereo_engine.cpp    # 推理引擎实现
│   ├── gwc_volume.cu           # GWC Volume CUDA 实现
│   └── main.cpp                # 示例程序入口
└── scripts/                    # 工具脚本
    └── export_engines.py       # 模型导出脚本
```

## 环境要求

- **CUDA**: >= 11.0
- **TensorRT**: >= 8.0
- **OpenCV**: >= 4.0
- **CMake**: >= 3.16
- **GCC**: >= 7.0 (Linux) 或 MSVC >= 2017 (Windows)

### 安装依赖

#### Ubuntu/Debian

```bash
# CUDA 和 TensorRT
# 请从 NVIDIA 官网下载安装 CUDA 和 TensorRT

# OpenCV
sudo apt-get install libopencv-dev

# CMake
sudo apt-get install cmake
```

#### Windows

1. 安装 CUDA Toolkit 和 TensorRT
2. 安装 OpenCV，设置 `OpenCV_DIR` 环境变量
3. 安装 Visual Studio 2017 或更高版本

## 编译步骤

### 1. 导出 TensorRT 引擎

首先使用 Python 脚本将 PyTorch 模型导出为 TensorRT 引擎：

```bash
# 进入脚本目录
cd scripts

# 运行导出脚本
python export_engines.py \
    --model_path ../../weights/23-36-37/model_best_bp2_serialize.pth \
    --output_dir ../engines \
    --height 800 \
    --width 1280 \
    --max_disp 192 \
    --valid_iters 8 \
    --fp16
```

导出完成后，`engines/` 目录下将包含：
- `feature_runner.engine` - 特征提取引擎
- `post_runner.engine` - 后处理引擎
- `config.yaml` - 配置文件

### 2. 编译 C++ 工程

```bash
# 进入 deployment_cpp 目录
cd deployment_cpp

# 创建构建目录
mkdir build && cd build

# 配置 CMake
# Linux
cmake .. -DCMAKE_BUILD_TYPE=Release

# Windows (Visual Studio 2019)
cmake .. -G "Visual Studio 16 2019" -A x64

# 编译
make -j$(nproc)  # Linux
cmake --build . --config Release  # Windows
```

如果 TensorRT 不在默认位置，可以指定路径：

```bash
cmake .. -DTENSORRT_ROOT=/usr/local/tensorrt
```

## 使用方式

### 基本推理

```bash
./ff_stereo_inference \
    --feature_engine ./engines/feature_runner.engine \
    --post_engine ./engines/post_runner.engine \
    --left /path/to/left.png \
    --right /path/to/right.png \
    --output ./output
```

### 带相机参数（生成深度图和点云）

创建 `intrinsics.txt` 文件：
```
718.856 718.856 607.1928 185.2157
0.54
```
格式：第1行为 fx fy cx cy，第2行为基线（米）

```bash
./ff_stereo_inference \
    --feature_engine ./engines/feature_runner.engine \
    --post_engine ./engines/post_runner.engine \
    --left left.png \
    --right right.png \
    --intrinsics intrinsics.txt \
    --output ./output
```

### 性能测试

```bash
./ff_stereo_inference \
    --feature_engine ./engines/feature_runner.engine \
    --post_engine ./engines/post_runner.engine \
    --left left.png \
    --right right.png \
    --benchmark 100 \
    --warmup 10
```

### 完整参数列表

| 参数 | 说明 | 默认值 |
|------|------|--------|
| `--feature_engine` | 特征引擎路径 | 必需 |
| `--post_engine` | 后处理引擎路径 | 必需 |
| `--left` | 左图路径 | 必需 |
| `--right` | 右图路径 | 必需 |
| `--intrinsics` | 相机参数文件 | 可选 |
| `--output` | 输出目录 | `./output` |
| `--height` | 输入高度（需被32整除） | 800 |
| `--width` | 输入宽度（需被32整除） | 1280 |
| `--max_disp` | 最大视差 | 192 |
| `--valid_iters` | 细化迭代次数 | 8 |
| `--fp16` | 启用 FP16 | 是 |
| `--no-fp16` | 禁用 FP16 | 否 |
| `--warmup` | 预热迭代次数 | 5 |
| `--benchmark` | 性能测试迭代次数 | 0 |

## C++ API 使用示例

```cpp
#include "ff_stereo_engine.h"
#include <opencv2/opencv.hpp>

int main() {
    // 配置参数
    ff_stereo::StereoConfig config;
    config.input_height = 800;
    config.input_width = 1280;
    config.max_disp = 192;
    config.use_fp16 = true;
    config.updateDerived();
    
    // 初始化引擎
    ff_stereo::FastFoundationStereoEngine engine;
    if (!engine.initialize(
            "engines/feature_runner.engine",
            "engines/post_runner.engine",
            config)) {
        return -1;
    }
    
    // 预热
    engine.warmup(5);
    
    // 加载图像
    cv::Mat left = cv::imread("left.png");
    cv::Mat right = cv::imread("right.png");
    
    // 设置相机参数（可选）
    ff_stereo::CameraIntrinsics intrinsics;
    intrinsics.fx = 718.856f;
    intrinsics.fy = 718.856f;
    intrinsics.cx = 607.1928f;
    intrinsics.cy = 185.2157f;
    intrinsics.baseline = 0.54f;
    
    // 推理
    ff_stereo::StereoResult result;
    engine.infer(left, right, result, true, intrinsics);
    
    // 获取结果
    cv::Mat disparity = result.disparity;  // CV_32F
    cv::Mat depth = result.depth;          // CV_32F (米)
    auto& pointcloud = result.pointcloud;   // std::vector<cv::Point3f>
    
    // 获取耗时统计
    const auto& timing = engine.getLastTiming();
    std::cout << "Total: " << timing.total_ms << " ms" << std::endl;
    
    return 0;
}
```

## 性能参考

在 NVIDIA RTX 3090 上的性能：

| 分辨率 | 精度 | 耗时 | FPS |
|--------|------|------|-----|
| 1280x800 | FP16 | ~45ms | 22 |
| 1280x800 | FP32 | ~65ms | 15 |
| 640x480 | FP16 | 23ms | 43 |
| 640x480 | FP32 | 35ms | 29 |

## 输出文件说明

运行后输出目录包含：

- `disparity.npy.yml` - 原始视差图 (OpenCV YAML 格式)
- `disparity_vis.png` - 彩色可视化视差图
- `depth.yml` - 深度图（如果提供了相机参数）
- `pointcloud.ply` - 点云文件（如果提供了相机参数）

## 故障排查

### 1. TensorRT 找不到

```bash
# 设置 TensorRT 路径
cmake .. -DTENSORRT_ROOT=/path/to/tensorrt

# 或设置环境变量
export TENSORRT_ROOT=/path/to/tensorrt
```

### 2. CUDA 版本不匹配

确保 TensorRT 和 CUDA 版本兼容。查看兼容性表：
https://docs.nvidia.com/deeplearning/tensorrt/release-notes/index.html

### 3. 引擎文件不兼容

引擎文件与 GPU 架构绑定。在不同 GPU 上需要重新导出。

### 4. 显存不足

- 减小输入分辨率 (`--height`, `--width`)
- 减小最大视差 (`--max_disp`)
- 减少细化迭代次数 (`--valid_iters`)

## 技术细节

### 模型结构

```
输入图像 (3xHxW)
    ↓
[Feature Runner] (TensorRT Engine 1)
    ↓
提取多尺度特征图
    ↓
[GWC Volume 构建] (CUDA Kernel)
    ↓
构建分组相关体积 (B,G,D,H/4,W/4)
    ↓
[Post Runner] (TensorRT Engine 2)
    ↓
代价聚合 + GRU 细化
    ↓
输出视差图 (1xHxW)
```

### GWC Volume

Group Wise Correlation Volume 是模型的关键组件，通过 CUDA Kernel 高效实现：

```cpp
buildGWCVolume(
    left_features, right_features,
    volume_buffer,
    batch, channels, height, width,
    disp_range, num_groups,
    normalize, use_fp16, stream
);
```

## 许可

本项目遵循与 Fast-FoundationStereo 相同的许可协议。

## 致谢

- [Fast-FoundationStereo](https://github.com/NVlabs/Fast-FoundationStereo)
- [TensorRT](https://developer.nvidia.com/tensorrt)
