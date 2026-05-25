# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 项目概述

本仓库包含三个相互关联的项目，构成一套完整的实时双目立体视觉点云采集系统：

| 子项目 | 说明 |
|--------|------|
| `Fast-FoundationStereo/` | NVIDIA CVPR 2026 实时零样本双目立体匹配模型（Python + TensorRT C++ 部署） |
| `ModelDeploy/` | 集成 Orbbec 双目相机 + Fast-FoundationStereo TensorRT 引擎的 C++/CUDA 实时点云采集应用 |
| `OrbbecSDK/` | Orbbec 3D 相机 SDK v2.7.6 工作区，含 AllInOne C++ 封装库和多个 demo |

**数据流：** Orbbec 双目相机 → 硬件时间戳对齐的左右 IR 图像 → Fast-FoundationStereo TensorRT 推理（特征提取 → GWC Volume → 代价聚合 + GRU 细化）→ 视差图 → 深度图 → PLY 点云

## 关键构建命令

### ModelDeploy（主应用 — C++/CUDA）

```powershell
cd ModelDeploy
mkdir build; cd build
cmake .. -G "Visual Studio 17 2022" -A x64 -DTENSORRT_ROOT="D:/TensorRT-10.15.1.29"
cmake --build . --config Release
# 输出: build/Release/model_deploy.exe
```

运行前需确保以下 DLL 在 exe 同级目录（构建后自动从 `../OrbbecSDK/bin` 复制）：
- `OrbbecSDK.dll`, `depthengine.dll`, `ob_frame_processor.dll`
- `opencv_world340.dll`
- `msvcp140.dll`, `vcruntime140.dll`

运行：
```powershell
# 无头连续采集（推荐）
./model_deploy.exe --feature_engine <engine> --post_engine <engine> --continuous --output ./output

# 交互模式
./model_deploy.exe --feature_engine <engine> --post_engine <engine> --intrinsics intrinsics.txt --output ./output
# 交互命令: c=捕获并推理, b=50轮benchmark, q=退出
```

完整 CLI 参数：

| 参数 | 默认值 | 说明 |
|------|--------|------|
| `--feature_engine` | (必需) | feature_runner.engine 路径 |
| `--post_engine` | (必需) | post_runner.engine 路径 |
| `--intrinsics` | — | 内参文件，指定后**优先于相机内参** |
| `--output` | `./output` | 输出目录 |
| `--cam_w`, `--cam_h` | 1280, 800 | 相机分辨率（Gemini 435Le 仅 1280×800@10fps） |
| `--model_w`, `--model_h` | 1280, 800 | 模型输入（须被 32 整除，须匹配 TRT 引擎） |
| `--max_disp` | 192 | 最大视差 |
| `--valid_iters` | 8 | GRU 细化迭代数 |
| `--no-fp16` | — | 禁用 FP16 |
| `--no-denoise` | — | 禁用去噪 |
| `--zfar` | 100 | 最大深度 (m) |
| `--gui` | — | GUI 实时预览模式 |
| `--continuous` | — | 无头连续采集 |
| `--warmup` | 5 | 预热帧数 |
| `--benchmark` | 0 | Benchmark N 次 |

### Fast-FoundationStereo Python 推理

```bash
# Python 环境: Fast-FoundationStereo/.venv/Scripts/python.exe
.venv/Scripts/python.exe scripts/run_demo.py \
    --model_dir weights/23-36-37/model_best_bp2_serialize.pth \
    --left_file demo_data/left.png --right_file demo_data/right.png \
    --intrinsic_file demo_data/K.txt --out_dir output/ \
    --valid_iters 8 --max_disp 192 --zfar 100

# TRT 版本（使用导出的引擎）
.venv/Scripts/python.exe scripts/run_demo_tensorrt.py \
    --left_file <img> --right_file <img> --intrinsic_file demo_data/K.txt \
    --out_dir output/ --zfar 100
```

### Fast-FoundationStereo ONNX → TensorRT 导出

**当前引擎已导出于 `Fast-FoundationStereo/output/`（800×1280，FP16）。** 如需重建：

```bash
# 1. PyTorch → ONNX（当前引擎: --height 800 --width 1280）
python scripts/make_onnx.py --model_dir weights/23-36-37/model_best_bp2_serialize.pth --save_path output/ --height 800 --width 1280

# 2. ONNX → TensorRT
trtexec --onnx=output/feature_runner.onnx --saveEngine=output/feature_runner.engine --fp16 --useCudaGraph
trtexec --onnx=output/post_runner.onnx --saveEngine=output/post_runner.engine --fp16 --useCudaGraph
```

### Fast-FoundationStereo 独立 C++ 部署

```bash
cd Fast-FoundationStereo/deployment_cpp
mkdir build && cd build
cmake .. -DCMAKE_BUILD_TYPE=Release -DTENSORRT_ROOT=/path/to/tensorrt
make -j$(nproc)
# 可执行文件: ff_stereo_inference
```

## 关键架构细节

### ModelDeploy 依赖项（全部为原生 C/C++/CUDA）

| 依赖 | 路径/版本 | 用途 |
|------|----------|------|
| CUDA | `C:/Program Files/NVIDIA GPU Computing Toolkit/CUDA/v13.2` | GPU 计算 |
| TensorRT | `D:/TensorRT-10.15.1.29` | 深度学习推理引擎 |
| OpenCV | `D:/opencv/build` | 图像 I/O 与处理 |
| OrbbecSDK | `../OrbbecSDK`（相对路径） | 双目相机 SDK |
| MSVC 2022 | BuildTools 14.44 | C++ 编译器 |

### ModelDeploy 源码结构

```
ModelDeploy/
├── include/
│   ├── stereo_camera.h         # StereoCamera 类 + StereoFramePair 结构体
│   └── pointcloud_utils.h      # Arguments 结构体 + 点云/视差保存函数声明
├── src/
│   ├── main.cpp                # CLI 参数解析，相机/引擎初始化，交互循环
│   ├── stereo_camera.cpp       # Orbbec 相机封装：设备发现、流配置、硬件帧同步、Y8→BGR
│   └── pointcloud_utils.cpp    # PLY 保存、TURBO 视差可视化、Arguments::parse()
└── CMakeLists.txt              # 交叉引用 Fast-FoundationStereo C++ 引擎源码编译
```

CMake 构建时交叉引用了 `Fast-FoundationStereo/deployment_cpp/` 中的：
- `src/ff_stereo_engine.cpp` — TensorRT 推理管线
- `src/gwc_volume.cu` — GWC Volume CUDA 内核
- `include/ff_stereo_engine.h` — 引擎 API

### TensorRT 推理管线（两引擎架构）

模型被拆分为两个 TRT 引擎，中间通过 CUDA kernel 连接：

```
左右目图像 (CV_8UC3 BGR)
  → [CPU Preprocess] BGR→RGB, HWC→CHW (float [0,255]), 上传 GPU
  → [feature_runner.engine] EdgeNeXt 特征提取 + ImageNet 归一化 → 多尺度特征图 (1/4, 1/8, 1/16, 1/32)
  → [GWC Volume CUDA Kernel] 左/右特征分组相关 → 3D 代价体积
  → [post_runner.engine] 代价聚合 + GRU 迭代细化 (valid_iters 次) → 视差图
  → [CPU Postprocess] 视差→深度 (z = fx*baseline/disp) → 3D 点云 → PLY
```

### 相机时间戳对齐机制

1. `ob::Config` 设置 `OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE`：FrameSet 必须包含所有已启用流
2. `pipeline->enableFrameSync()`：SDK 基于硬件时间戳自动对齐左右目帧
3. 从同一 FrameSet 提取 `OB_FRAME_IR_LEFT` 和 `OB_FRAME_IR_RIGHT`，时间戳差异在微秒级

### 图像格式转换链

Orbbec IR 输出为 Y8 (CV_8UC1) → 相机封装转为 GRAY2BGR (CV_8UC3，三通道相同值) → 引擎预处理: BGR→RGB, 转 float [0,255], HWC→CHW → TRT 引擎内置 ImageNet normalize (mean=[0.485,0.456,0.406], std=[0.229,0.224,0.225])

**注意：** 不要额外做 ImageNet 归一化——引擎 ONNX 导出时已包含 `normalize_image`。

### Fast-FoundationStereo 模型三组件（14.6M 参数）

1. **EdgeNeXt Student Feature Extractor**（`core/extractor.py`）：基于 `timm/edgenext_small`，从 FoundationStereo 知识蒸馏而来
2. **Blockwise NAS Cost Filtering**（`core/foundation_stereo.py`, `core/submodule.py`）：GWC 体积 + concat 体积 + hourglass 网络 + transformer 注意力
3. **SelectiveConvGRU Refinement**（`core/update.py`）：双核大小选择性卷积 GRU，通过注意力门控

### 点云后处理管线（视差 → PLY）

视差图生成后经过三步后处理（匹配 Python `run_demo_tensorrt.py` 默认行为）：

1. **`remove_invisible`** — 剔除左边缘遮挡点：`w - d < 0` 的像素置为无效
2. **`zfar` 裁剪** — 深度 > `--zfar`(默认 100m) 的点丢弃
3. **`denoise_cloud`** — 深度一致性滤波：对每个有效点检查 5×5 窗口内是否有 ≥4 个邻居深度差 ≤3cm；孤立的离群噪点被移除

可用 `--no-denoise` 禁用来对比效果。去噪约移除 6% 的点。

### 引擎张量信息（800×1280 引擎）

当前 TRT 引擎导出参数：`image_size: [800, 1280]`, `max_disp: 192`, `n_downsample: 2`

| 引擎 | 张量 | Shape | Dtype |
|------|------|-------|-------|
| FE IN | left, right | [1,3,800,1280] | FP32 |
| FE OUT | features_left_04 | [1,**224**,200,320] | FP32 |
| FE OUT | features_left_08 | [1,**192**,100,160] | FP32 |
| FE OUT | features_left_16 | [1,**320**,50,80] | FP32 |
| FE OUT | features_left_32 | [1,**304**,25,40] | FP32 |
| FE OUT | features_right_04 | [1,224,200,320] | FP32 |
| FE OUT | stem_2x | [1,16,400,640] | FP32 |
| PE IN | gwc_volume | [1,8,48,200,320] | **FP16** |
| PE OUT | disp | [1,1,800,1280] | FP32 |

**关键：** `allocBuffer` 会查询引擎实际 tensor shape 分配 buffer（不依赖 fallback 值）。GWC volume 由 CUDA kernel 在 FP32 计算后转为 FP16 喂入 post_runner。

### 速度/精度权衡

- 不同 checkpoint（`23-36-37` 最精确最慢，`20-30-48` 最快）
- `valid_iters`: 4（快）或 8（精确）
- `max_disp`: 默认 192，增大会变慢
- `scale`: 图像下采样因子
- `hiera`: 启用分层两遍推理

### OrbbecSDK 关键路径

| 目录 | 说明 |
|------|------|
| `OrbbecSDK/AllInOne/` | C++ OOP 封装库（单头文件、RAII、异常处理），含 7 个示例 |
| `OrbbecSDK/demo/` | 双目 IR 图像采集 demo (`stereo_capture.exe`) |
| `OrbbecSDK/demo2/` | 多相机网络流预览 + 深度坐标系验证工具 |
| `OrbbecSDK/lib/OrbbecSDK.lib` | SDK 导入库 |
| `OrbbecSDK/bin/OrbbecSDK.dll` | SDK 运行时 DLL |
| `OrbbecSDK/include/libobsensor/` | C/C++ API 头文件 |

支持的相机：Gemini 335（848x480@30fps）、Gemini 435（1280x800@10fps）系列

### 关键配置文件

| 文件 | 用途 |
|------|------|
| `Fast-FoundationStereo/weights/cfg.yaml` | 模型超参数（hidden_dims, max_disp, vit_size 等） |
| `OrbbecSDK/lib/OrbbecSDKConfig.cmake` | CMake find_package 配置，版本 2.7.6 |
| 内参文件格式 | 第 1 行: `fx fy cx cy`，第 2 行: `baseline`(米) |

## 内参处理逻辑

`main.cpp` 中内参加载优先级：`--intrinsics <file>` **高于**相机 OBCalibrationParam。

相机内参来自 `stereo_camera.cpp` 的 `getIntrinsics()`：
- 读取 `OBCalibrationParam.intrinsics[OB_SENSOR_IR_LEFT]`（含 `width`/`height` 字段）
- 若校准分辨率 ≠ 流分辨率，自动缩放 fx/fy/cx/cy
- 基线来自 `extrinsics[IR_LEFT][IR_RIGHT].trans[0] / 1000.0`（mm→m）

内参文件格式（C++ 用）：第 1 行 `fx fy cx cy`，第 2 行 `baseline`（米）。
**注意：** Python `demo_data/K.txt` 是 3×3 矩阵格式，不能直接给 C++ 用。

Gemini 435Le IR 相机典型内参（1280×800）：`fx=625.155, cx=635, cy=403.5, baseline=0.0956m`。

## 注意事项

- TRT 引擎输入固定为 [1,3,800,1280]，**不能改**模型尺寸（除非重建引擎）
- 模型输入尺寸 (`--model_w`, `--model_h`) 必须能被 32 整除，且**必须匹配引擎导出时的分辨率**
- Gemini 435Le IR 传感器仅支持 1280×800@10fps / 1280×800@5fps
- `--no-fp16` 禁用 FP16 精度（默认开启）
- 推理需要约 2-4GB GPU 显存
- 本项目依赖 Fast-FoundationStereo 的 NVIDIA Source Code License（非商业研究用途）
- ModelDeploy 没有自动化测试，通过交互式捕获或 `--continuous` 验证
- Python 环境使用 `.venv`（`Fast-FoundationStereo/.venv/Scripts/python.exe`），非 conda
- Python TRT 和 C++ TRT 推理输出已验证**完全一致**（相关度 1.0000），问题排查时先排除引擎差异
