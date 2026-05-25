# ModelDeploy - 双目立体视觉实时点云采集系统

本项目基于 **Fast-FoundationStereo** 深度学习模型和 **OrbbecSDK** 双目相机SDK，实现了实时双目图像采集、时间戳对齐、立体匹配推理和点云生成功能。

## 功能特性

- **实时双目采集**：通过 OrbbecSDK 获取双目相机左右目（IR Left/Right）图像
- **时间戳对齐**：利用 OrbbecSDK 的 FrameSync 机制，确保左右目图像硬件时间戳同步
- **深度学习推理**：集成 Fast-FoundationStereo TensorRT C++ 推理引擎，高效计算视差图
- **点云生成**：根据相机内参将视差图转换为 3D 点云，保存为 PLY 格式
- **交互式操作**：支持命令行交互，按需捕获帧并保存结果

## 项目结构

```
ModelDeploy/
├── CMakeLists.txt              # 构建配置
├── README.md                   # 本文件
├── include/
│   ├── stereo_camera.h         # Orbbec 双目相机封装
│   └── pointcloud_utils.h      # 点云保存与参数解析工具
└── src/
    ├── main.cpp                # 主程序入口
    ├── stereo_camera.cpp       # 相机采集与时间戳对齐实现
    └── pointcloud_utils.cpp    # PLY保存、视差可视化、参数解析
```

## 依赖项

| 依赖 | 版本 | 说明 |
|------|------|------|
| CUDA | >= 11.0 | GPU 计算 |
| TensorRT | >= 8.0 | 模型推理引擎 |
| OpenCV | >= 4.0 | 图像处理 |
| CMake | >= 3.16 | 构建系统 |
| OrbbecSDK | >= 1.0 | 双目相机SDK |
| MSVC / GCC | >= 2017 / 7.0 | 编译器 |

## 构建步骤

### Windows (Visual Studio)

```powershell
cd C:\Users\m1770\Desktop\EngineerDeploy\ModelDeploy
mkdir build
cd build
cmake .. -G "Visual Studio 17 2022" -A x64 -DTENSORRT_ROOT="<TensorRT安装路径>"
cmake --build . --config Release
```

### Linux

```bash
cd /path/to/ModelDeploy
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DTENSORRT_ROOT=/usr/local/tensorrt
make -j$(nproc)
```

**说明**：
- `TENSORRT_ROOT` 默认为 `${CUDA_TOOLKIT_ROOT_DIR}`，如果你的 TensorRT 安装在其他位置，请显式指定。
- 构建成功后，`model_deploy.exe`（Windows）或 `model_deploy`（Linux）将位于 `build/Release/` 或 `build/` 目录下。
- Windows 构建后会自动将 OrbbecSDK 的运行时 DLL 复制到输出目录。

## 运行前准备

### 1. 准备 TensorRT Engine 文件

确保你拥有 Fast-FoundationStereo 导出的 engine 文件：
- `feature_runner.engine` — 特征提取引擎
- `post_runner.engine` — 后处理引擎

如果还没有，可以在 Fast-FoundationStereo 项目中使用以下命令导出：

```bash
cd C:\Users\m1770\Desktop\EngineerDeploy\Fast-FoundationStereo
trtexec --onnx=output/feature_runner.onnx --saveEngine=output/feature_runner.engine --fp16 --useCudaGraph
trtexec --onnx=output/post_runner.onnx --saveEngine=output/post_runner.engine --fp16 --useCudaGraph
```

### 2. 准备相机内参文件（可选，用于生成点云）

内参文件格式（纯文本）：
```
fx fy cx cy
baseline
```

示例 (`intrinsics.txt`)：
```
600.0 600.0 320.0 240.0
0.12
```

- `fx`, `fy`: 焦距（像素）
- `cx`, `cy`: 主点坐标（像素）
- `baseline`: 双目基线距离（米）

## 使用方法

### 基本用法

```powershell
./model_deploy.exe --feature_engine ../Fast-FoundationStereo/output/feature_runner.engine --post_engine ../Fast-FoundationStereo/output/post_runner.engine --intrinsics intrinsics.txt
```

### 完整参数

```powershell
./model_deploy.exe \
    --feature_engine <path>     # 特征引擎路径（必填）
    --post_engine <path>        # 后处理引擎路径（必填）
    --intrinsics <path>         # 内参文件路径（可选）
    --output <path>             # 输出目录（默认: ./output）
    --cam_w <int>               # 相机宽度（默认: 1280）
    --cam_h <int>               # 相机高度（默认: 800）
    --cam_fps <int>             # 相机帧率（默认: 30）
    --model_w <int>             # 模型输入宽度（默认: 1280，需被32整除）
    --model_h <int>             # 模型输入高度（默认: 800，需被32整除）
    --max_disp <int>            # 最大视差（默认: 192）
    --valid_iters <int>         # GRU迭代次数（默认: 8）
    --no-fp16                   # 禁用FP16精度
    --warmup <int>              # 预热迭代次数（默认: 5）
    --benchmark <int>           # 运行N次推理的基准测试
```

### 交互式命令

程序启动后进入交互模式，支持以下命令：

| 命令 | 功能 |
|------|------|
| `c` | 捕获当前时间戳对齐的左右目图像，进行推理并保存点云（PLY）、视差图、深度图和原始图像 |
| `b` | 运行 50 次推理的性能基准测试 |
| `q` | 退出程序 |

### 输出文件

每次按 `c` 捕获后，输出目录将生成以下文件：

```
output/
├── capture_0001_left.png          # 左目原始图像
├── capture_0001_right.png         # 右目原始图像
├── capture_0001_disparity.png     # 视差图可视化（COLORMAP_TURBO）
├── capture_0001_depth.yml         # 深度图（YAML格式，米）
└── capture_0001_pointcloud.ply    # 3D点云（PLY格式，ASCII，含RGB颜色）
```

## 技术细节

### 时间戳对齐机制

本项目采用 OrbbecSDK 的 **硬件帧同步** 实现左右目时间戳对齐：

1. 在 `ob::Config` 中设置 `OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE`，确保 `FrameSet` 必须包含所有已启用的流类型。
2. 调用 `pipeline->enableFrameSync()`，SDK 会根据帧的硬件时间戳自动对齐左右目帧。
3. 捕获时从同一 `FrameSet` 中提取 `OB_FRAME_IR_LEFT` 和 `OB_FRAME_IR_RIGHT`，两者时间戳差异通常在微秒级。

### 图像格式转换

OrbbecSDK 输出的 IR 图像为 Y8（单通道灰度）格式，而 Fast-FoundationStereo 模型期望 3 通道输入。转换流程：

```
Y8 (CV_8UC1)  ->  GRAY2BGR  ->  CV_8UC3 (BGR)
                              ->  引擎预处理自动 BGR2RGB + Resize + Normalize
```

### 推理流程

```
左右目图像 (3xHxW)
    ↓
[Preprocess] Resize -> BGR2RGB -> ImageNet 归一化 -> CHW -> GPU
    ↓
[Feature Runner] TensorRT 提取多尺度特征图
    ↓
[GWC Volume] CUDA Kernel 构建分组相关体积
    ↓
[Post Runner] TensorRT 代价聚合 + GRU 细化
    ↓
视差图 (1xHxW)
    ↓
[Postprocess] 视差转深度 -> 深度转点云 (x=(u-cx)*z/fx, y=(v-cy)*z/fy, z=depth)
    ↓
保存 PLY 文件
```

## 注意事项

1. **模型输入尺寸**：`model_w` 和 `model_h` 必须能被 32 整除。如果相机分辨率与模型输入尺寸不一致，引擎会自动进行 `INTER_LINEAR` resize。
2. **Orbbec 相机要求**：需要支持 `OB_SENSOR_IR_LEFT` 和 `OB_SENSOR_IR_RIGHT` 的双目相机（如 Gemini 系列、Femto 系列等）。
3. **DLL 依赖（Windows）**：运行时需要以下 DLL 位于可执行文件同级目录：
   - `OrbbecSDK.dll`
   - `depthengine.dll`
   - `ob_frame_processor.dll`
   - `opencv_world340.dll`
   - MSVC 运行时 (`msvcp140.dll`, `vcruntime140.dll` 等)
4. **显存需求**：根据输入分辨率不同，推理需要约 2-4GB GPU 显存。

## 许可证

本项目基于 Fast-FoundationStereo 和 OrbbecSDK 构建，遵循各自的原许可证协议。
