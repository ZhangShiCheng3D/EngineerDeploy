/**
 * Fast-FoundationStereo TensorRT Inference Engine Implementation
 */

#include "ff_stereo_engine.h"
#include "gwc_volume.cuh"
#include <cuda_runtime.h>
#include <NvOnnxParser.h>
#include <fstream>
#include <iostream>
#include <chrono>
#include <opencv2/imgproc.hpp>
#include <opencv2/calib3d.hpp>
#ifdef HAS_PCL
#include <pcl/point_types.h>
#include <pcl/filters/radius_outlier_removal.h>
#endif

namespace ff_stereo {

void Logger::log(Severity severity, const char* msg) noexcept {
    if (severity <= min_severity_) {
        switch (severity) {
            case Severity::kINTERNAL_ERROR: std::cerr << "[TRT INTERNAL ERROR] " << msg << std::endl; break;
            case Severity::kERROR: std::cerr << "[TRT ERROR] " << msg << std::endl; break;
            case Severity::kWARNING: std::cerr << "[TRT WARNING] " << msg << std::endl; break;
            case Severity::kINFO: std::cout << "[TRT INFO] " << msg << std::endl; break;
            case Severity::kVERBOSE: std::cout << "[TRT VERBOSE] " << msg << std::endl; break;
        }
    }
}

FastFoundationStereoEngine::FastFoundationStereoEngine() = default;

FastFoundationStereoEngine::~FastFoundationStereoEngine() {
    release();
}

FastFoundationStereoEngine::FastFoundationStereoEngine(FastFoundationStereoEngine&& other) noexcept
    : logger_(other.logger_), runtime_(other.runtime_)
    , feature_engine_(other.feature_engine_), post_engine_(other.post_engine_)
    , feature_context_(other.feature_context_), post_context_(other.post_context_)
    , config_(other.config_), initialized_(other.initialized_)
    , buffers_(other.buffers_), last_timing_(other.last_timing_), stream_(other.stream_)
{
    other.runtime_ = nullptr;
    other.feature_engine_ = nullptr; other.post_engine_ = nullptr;
    other.feature_context_ = nullptr; other.post_context_ = nullptr;
    other.initialized_ = false;
    other.buffers_ = DeviceBuffers{};
    other.stream_ = nullptr;
}

FastFoundationStereoEngine& FastFoundationStereoEngine::operator=(FastFoundationStereoEngine&& other) noexcept {
    if (this != &other) {
        release();
        logger_ = other.logger_; runtime_ = other.runtime_;
        feature_engine_ = other.feature_engine_; post_engine_ = other.post_engine_;
        feature_context_ = other.feature_context_; post_context_ = other.post_context_;
        config_ = other.config_; initialized_ = other.initialized_;
        buffers_ = other.buffers_; last_timing_ = other.last_timing_; stream_ = other.stream_;
        other.runtime_ = nullptr;
        other.feature_engine_ = nullptr; other.post_engine_ = nullptr;
        other.feature_context_ = nullptr; other.post_context_ = nullptr;
        other.initialized_ = false;
        other.buffers_ = DeviceBuffers{};
        other.stream_ = nullptr;
    }
    return *this;
}

void FastFoundationStereoEngine::release() {
    freeBuffers();
    if (feature_context_) { delete feature_context_; feature_context_ = nullptr; }
    if (post_context_) { delete post_context_; post_context_ = nullptr; }
    if (feature_engine_) { delete feature_engine_; feature_engine_ = nullptr; }
    if (post_engine_) { delete post_engine_; post_engine_ = nullptr; }
    if (runtime_) { delete runtime_; runtime_ = nullptr; }
    if (stream_) { cudaStreamDestroy(stream_); stream_ = nullptr; }
    initialized_ = false;
}

bool FastFoundationStereoEngine::loadEngine(const std::string& path,
                                             nvinfer1::ICudaEngine** engine,
                                             nvinfer1::IExecutionContext** context) {
    std::ifstream file(path, std::ios::binary);
    if (!file.good()) {
        std::cerr << "Failed to open engine file: " << path << std::endl;
        return false;
    }
    file.seekg(0, std::ios::end);
    size_t size = file.tellg();
    file.seekg(0, std::ios::beg);
    std::vector<char> engineData(size);
    file.read(engineData.data(), size);
    file.close();
    if (!runtime_) {
        runtime_ = nvinfer1::createInferRuntime(logger_);
        if (!runtime_) {
            std::cerr << "Failed to create TensorRT runtime" << std::endl;
            return false;
        }
    }
    *engine = runtime_->deserializeCudaEngine(engineData.data(), size);
    if (!*engine) {
        std::cerr << "Failed to deserialize engine: " << path << std::endl;
        return false;
    }
    *context = (*engine)->createExecutionContext();
    if (!*context) {
        std::cerr << "Failed to create execution context: " << path << std::endl;
        return false;
    }
    return true;
}

static std::vector<int64_t> getTensorShape(nvinfer1::ICudaEngine* engine, const char* name) {
    std::vector<int64_t> shape;
    int nb_dims = engine->getTensorShape(name).nbDims;
    for (int i = 0; i < nb_dims; ++i) shape.push_back(engine->getTensorShape(name).d[i]);
    return shape;
}

static size_t calcSize(const std::vector<int64_t>& shape, size_t elem_size) {
    size_t size = elem_size;
    for (auto dim : shape) size *= (dim < 0 ? 1 : dim);
    return size;
}

bool FastFoundationStereoEngine::allocateBuffers() {
    const int B = config_.batch_size;
    const int H = config_.input_height;
    const int W = config_.input_width;
    const int fH = config_.feat_height;
    const int fW = config_.feat_width;
    const int D = config_.disp_range;
    const int G = config_.num_groups;

    size_t img_size = B * 3 * H * W * sizeof(float);
    cudaMalloc(&buffers_.d_left, img_size);
    cudaMalloc(&buffers_.d_right, img_size);

    auto allocBuffer = [&](void** ptr, size_t fallback_size, const char* name) -> size_t {
        size_t size = fallback_size;
        if (feature_engine_) {
            int num_tensors = feature_engine_->getNbIOTensors();
            for (int i = 0; i < num_tensors; ++i) {
                const char* tensor_name = feature_engine_->getIOTensorName(i);
                if (std::string(tensor_name) == name) {
                    auto shape = getTensorShape(feature_engine_, tensor_name);
                    size = calcSize(shape, sizeof(float));
                    break;
                }
            }
        }
        cudaMalloc(ptr, size);
        return size;
    };

    buffers_.feat_04_size = allocBuffer(reinterpret_cast<void**>(&buffers_.d_feat_left_04),
                                        B * 64 * fH * fW * sizeof(float), "features_left_04");
    buffers_.feat_08_size = allocBuffer(reinterpret_cast<void**>(&buffers_.d_feat_left_08),
                                        B * 128 * (fH/2) * (fW/2) * sizeof(float), "features_left_08");
    buffers_.feat_16_size = allocBuffer(reinterpret_cast<void**>(&buffers_.d_feat_left_16),
                                        B * 192 * (fH/4) * (fW/4) * sizeof(float), "features_left_16");
    buffers_.feat_32_size = allocBuffer(reinterpret_cast<void**>(&buffers_.d_feat_left_32),
                                        B * 256 * (fH/8) * (fW/8) * sizeof(float), "features_left_32");
    buffers_.feat_04_size = allocBuffer(reinterpret_cast<void**>(&buffers_.d_feat_right_04),
                                        buffers_.feat_04_size, "features_right_04");
    buffers_.stem_2x_size = allocBuffer(reinterpret_cast<void**>(&buffers_.d_stem_2x),
                                        B * 32 * (H/2) * (W/2) * sizeof(float), "stem_2x");

    // GWC volume: compute in FP32 (features are FP32), then convert to FP16 for TRT
    buffers_.gwc_volume_size = B * G * D * fH * fW * sizeof(float);
    cudaMalloc(&buffers_.d_gwc_volume, buffers_.gwc_volume_size);
    if (config_.use_fp16) {
        buffers_.gwc_volume_fp16_size = B * G * D * fH * fW * sizeof(__half);
        cudaMalloc(&buffers_.d_gwc_volume_fp16, buffers_.gwc_volume_fp16_size);
    }

    size_t disp_size = B * H * W * sizeof(float);
    cudaMalloc(&buffers_.d_disparity, disp_size);

    cudaStreamCreate(&stream_);
    return true;
}

void FastFoundationStereoEngine::freeBuffers() {
    auto free_if_not_null = [](void** ptr) {
        if (*ptr) { cudaFree(*ptr); *ptr = nullptr; }
    };
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_left));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_right));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_feat_left_04));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_feat_left_08));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_feat_left_16));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_feat_left_32));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_feat_right_04));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_stem_2x));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_gwc_volume));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_gwc_volume_fp16));
    free_if_not_null(reinterpret_cast<void**>(&buffers_.d_disparity));
}

bool FastFoundationStereoEngine::initialize(
    const std::string& feature_engine_path,
    const std::string& post_engine_path,
    const StereoConfig& config) {

    if (initialized_) { release(); }

    config_ = config;
    config_.updateDerived();

    if (config_.input_height % 32 != 0 || config_.input_width % 32 != 0) {
        std::cerr << "Error: Input dimensions must be divisible by 32. Got "
                  << config_.input_height << "x" << config_.input_width << std::endl;
        return false;
    }

    std::cout << "Initializing Fast-FoundationStereo Engine..." << std::endl;
    std::cout << "  Config input size: " << config_.input_height << "x" << config_.input_width << std::endl;
    std::cout << "  Max disparity: " << config_.max_disp << " (range: " << config_.disp_range << ")" << std::endl;
    std::cout << "  FP16: " << (config_.use_fp16 ? "Yes" : "No") << std::endl;

    // Print actual engine input tensor shapes for diagnostics
    if (!loadEngine(feature_engine_path, &feature_engine_, &feature_context_)) return false;
    {
        auto dumpEngine = [](nvinfer1::ICudaEngine* eng, const char* label) {
            int n = eng->getNbIOTensors();
            for (int i = 0; i < n; ++i) {
                const char* name = eng->getIOTensorName(i);
                auto mode = eng->getTensorIOMode(name);
                auto shape = eng->getTensorShape(name);
                auto dt = eng->getTensorDataType(name);
                const char* dts = dt==nvinfer1::DataType::kFLOAT?"FP32":dt==nvinfer1::DataType::kHALF?"FP16":"?";
                std::cout << "  [" << label << ":" << (mode==nvinfer1::TensorIOMode::kINPUT?"IN":"OUT") << "] '" << name << "': [";
                for (int j = 0; j < shape.nbDims; ++j) std::cout << (j?",":"") << shape.d[j];
                std::cout << "] " << dts << std::endl;
            }
        };
        dumpEngine(feature_engine_, "FE");
    }
    std::cout << "Loaded feature engine: " << feature_engine_path << std::endl;

    if (!loadEngine(post_engine_path, &post_engine_, &post_context_)) return false;
    {
        auto dumpEngine = [](nvinfer1::ICudaEngine* eng, const char* label) {
            int n = eng->getNbIOTensors();
            for (int i = 0; i < n; ++i) {
                const char* name = eng->getIOTensorName(i);
                auto mode = eng->getTensorIOMode(name);
                auto shape = eng->getTensorShape(name);
                auto dt = eng->getTensorDataType(name);
                const char* dts = dt==nvinfer1::DataType::kFLOAT?"FP32":dt==nvinfer1::DataType::kHALF?"FP16":"?";
                std::cout << "  [" << label << ":" << (mode==nvinfer1::TensorIOMode::kINPUT?"IN":"OUT") << "] '" << name << "': [";
                for (int j = 0; j < shape.nbDims; ++j) std::cout << (j?",":"") << shape.d[j];
                std::cout << "] " << dts << std::endl;
            }
        };
        dumpEngine(post_engine_, "PE");
    }
    std::cout << "Loaded post engine: " << post_engine_path << std::endl;

    if (!allocateBuffers()) {
        std::cerr << "Failed to allocate GPU buffers" << std::endl;
        return false;
    }

    initialized_ = true;
    std::cout << "Engine initialized successfully!" << std::endl;
    return true;
}

bool FastFoundationStereoEngine::preprocess(const cv::Mat& left, const cv::Mat& right) {
    const int H = config_.input_height;
    const int W = config_.input_width;
    auto start = std::chrono::high_resolution_clock::now();

    cv::Mat left_resized, right_resized;
    if (left.size() != cv::Size(W, H)) {
        cv::resize(left, left_resized, cv::Size(W, H), 0, 0, cv::INTER_LINEAR);
        cv::resize(right, right_resized, cv::Size(W, H), 0, 0, cv::INTER_LINEAR);
    } else {
        left_resized = left;
        right_resized = right;
    }

    cv::Mat left_float, right_float;
    left_resized.convertTo(left_float, CV_32FC3, 1.0f);
    right_resized.convertTo(right_float, CV_32FC3, 1.0f);
    // BGR → RGB: engine expects RGB order, [0,255] range (normalize_image is built into the TRT engine)
    cv::cvtColor(left_float, left_float, cv::COLOR_BGR2RGB);
    cv::cvtColor(right_float, right_float, cv::COLOR_BGR2RGB);

    std::vector<float> left_buffer(3 * H * W);
    std::vector<float> right_buffer(3 * H * W);

    for (int c = 0; c < 3; ++c) {
        for (int h = 0; h < H; ++h) {
            for (int w = 0; w < W; ++w) {
                int idx = c * H * W + h * W + w;
                left_buffer[idx] = left_float.at<cv::Vec3f>(h, w)[c];
                right_buffer[idx] = right_float.at<cv::Vec3f>(h, w)[c];
            }
        }
    }

    size_t img_size = 3 * H * W * sizeof(float);
    cudaMemcpyAsync(buffers_.d_left, left_buffer.data(), img_size, cudaMemcpyHostToDevice, stream_);
    cudaMemcpyAsync(buffers_.d_right, right_buffer.data(), img_size, cudaMemcpyHostToDevice, stream_);
    cudaStreamSynchronize(stream_);

    auto end = std::chrono::high_resolution_clock::now();
    last_timing_.preprocess_ms = std::chrono::duration<float, std::milli>(end - start).count();
    return true;
}

std::vector<std::string> FastFoundationStereoEngine::getTensorNames(
    nvinfer1::ICudaEngine* engine, nvinfer1::TensorIOMode mode) {
    std::vector<std::string> names;
    int num_tensors = engine->getNbIOTensors();
    for (int i = 0; i < num_tensors; ++i) {
        const char* name = engine->getIOTensorName(i);
        if (engine->getTensorIOMode(name) == mode) names.push_back(name);
    }
    return names;
}

bool FastFoundationStereoEngine::featureExtract() {
    auto start = std::chrono::high_resolution_clock::now();
    auto input_names = getTensorNames(feature_engine_, nvinfer1::TensorIOMode::kINPUT);
    auto output_names = getTensorNames(feature_engine_, nvinfer1::TensorIOMode::kOUTPUT);

    for (const auto& name : input_names) {
        if (name == "left") feature_context_->setTensorAddress(name.c_str(), buffers_.d_left);
        else if (name == "right") feature_context_->setTensorAddress(name.c_str(), buffers_.d_right);
    }

    for (const auto& name : output_names) {
        void* buffer = nullptr;
        if (name == "features_left_04") buffer = buffers_.d_feat_left_04;
        else if (name == "features_left_08") buffer = buffers_.d_feat_left_08;
        else if (name == "features_left_16") buffer = buffers_.d_feat_left_16;
        else if (name == "features_left_32") buffer = buffers_.d_feat_left_32;
        else if (name == "features_right_04") buffer = buffers_.d_feat_right_04;
        else if (name == "stem_2x") buffer = buffers_.d_stem_2x;
        if (buffer) feature_context_->setTensorAddress(name.c_str(), buffer);
    }

    if (!feature_context_->enqueueV3(stream_)) {
        std::cerr << "Feature extraction failed" << std::endl;
        return false;
    }
    cudaStreamSynchronize(stream_);

    auto end = std::chrono::high_resolution_clock::now();
    last_timing_.feature_extract_ms = std::chrono::duration<float, std::milli>(end - start).count();
    return true;
}

bool FastFoundationStereoEngine::buildGWCVolume() {
    auto start = std::chrono::high_resolution_clock::now();

    size_t channels = 64;
    if (buffers_.feat_04_size > 0) {
        channels = buffers_.feat_04_size / (config_.batch_size * config_.feat_height * config_.feat_width * sizeof(float));
    }

    // Compute GWC volume in FP32 (features from TRT engine are FP32)
    cudaError_t err = ::buildGWCVolume(
        buffers_.d_feat_left_04, buffers_.d_feat_right_04, buffers_.d_gwc_volume,
        config_.batch_size, static_cast<int>(channels),
        config_.feat_height, config_.feat_width,
        config_.disp_range, config_.num_groups,
        config_.normalize_gwc, false, stream_);  // use_fp16=false: features are FP32!

    if (err != cudaSuccess) {
        std::cerr << "GWC volume construction failed: " << cudaGetErrorString(err) << std::endl;
        return false;
    }
    cudaStreamSynchronize(stream_);

    // Convert FP32 GWC volume to FP16 for TRT engine input
    if (config_.use_fp16 && buffers_.d_gwc_volume_fp16) {
        int num_elements = config_.batch_size * config_.num_groups * config_.disp_range
                         * config_.feat_height * config_.feat_width;
        convertFP32toFP16GPU(buffers_.d_gwc_volume,
            static_cast<__half*>(buffers_.d_gwc_volume_fp16), num_elements, stream_);
        cudaStreamSynchronize(stream_);
    }

    auto end = std::chrono::high_resolution_clock::now();
    last_timing_.gwc_volume_ms = std::chrono::duration<float, std::milli>(end - start).count();
    return true;
}

bool FastFoundationStereoEngine::postProcess() {
    auto start = std::chrono::high_resolution_clock::now();
    auto input_names = getTensorNames(post_engine_, nvinfer1::TensorIOMode::kINPUT);
    auto output_names = getTensorNames(post_engine_, nvinfer1::TensorIOMode::kOUTPUT);

    static bool once = false;
    for (const auto& name : input_names) {
        void* buffer = nullptr;
        if (name == "features_left_04") buffer = buffers_.d_feat_left_04;
        else if (name == "features_left_08") buffer = buffers_.d_feat_left_08;
        else if (name == "features_left_16") buffer = buffers_.d_feat_left_16;
        else if (name == "features_left_32") buffer = buffers_.d_feat_left_32;
        else if (name == "features_right_04") buffer = buffers_.d_feat_right_04;
        else if (name == "stem_2x") buffer = buffers_.d_stem_2x;
        else if (name == "gwc_volume") {
            if (!once) {
                auto dt = post_engine_->getTensorDataType(name.c_str());
                std::cout << "[DIAG] post_engine input '" << name << "' dtype=";
                switch (dt) {
                    case nvinfer1::DataType::kFLOAT: std::cout << "FP32"; break;
                    case nvinfer1::DataType::kHALF:  std::cout << "FP16"; break;
                    case nvinfer1::DataType::kINT32: std::cout << "INT32"; break;
                    default: std::cout << (int)dt;
                }
                std::cout << ", feeding " << (config_.use_fp16 ? "FP16" : "FP32") << std::endl;
                once = true;
            }
            buffer = config_.use_fp16 ?
                static_cast<void*>(buffers_.d_gwc_volume_fp16) : buffers_.d_gwc_volume;
        }
        if (buffer) post_context_->setTensorAddress(name.c_str(), buffer);
    }

    for (const auto& name : output_names) {
        if (name == "disp") post_context_->setTensorAddress(name.c_str(), buffers_.d_disparity);
    }

    if (!post_context_->enqueueV3(stream_)) {
        std::cerr << "Post-processing failed" << std::endl;
        return false;
    }
    cudaStreamSynchronize(stream_);

    auto end = std::chrono::high_resolution_clock::now();
    last_timing_.post_process_ms = std::chrono::duration<float, std::milli>(end - start).count();
    return true;
}

bool FastFoundationStereoEngine::postprocessResult(StereoResult& result,
                                                    const CameraIntrinsics& intrinsics) {
    const int H = config_.input_height;
    const int W = config_.input_width;

    result.disparity.create(H, W, CV_32F);
    cudaMemcpy(result.disparity.data, buffers_.d_disparity, H * W * sizeof(float), cudaMemcpyDeviceToHost);
    result.disparity = cv::max(result.disparity, 0.0f);

    // remove_invisible: mark disparities invalid where right-image coords go out of bounds
    for (int h = 0; h < H; ++h) {
        for (int w = 0; w < W; ++w) {
            float d = result.disparity.at<float>(h, w);
            if (d > 0 && (w - d) < 0) {
                result.disparity.at<float>(h, w) = 0.0f;
            }
        }
    }

    if (intrinsics.valid()) {
        result.depth.create(H, W, CV_32F);
        #pragma omp parallel for
        for (int h = 0; h < H; ++h) {
            for (int w = 0; w < W; ++w) {
                float disp = result.disparity.at<float>(h, w);
                result.depth.at<float>(h, w) = (disp > 1.0f) ? (intrinsics.fx * intrinsics.baseline) / disp : 0.0f;
            }
        }

        // Build point cloud (with zfar filtering and denoise)
        // Apply connected-component-style outlier removal on the depth map first
        if (config_.denoise_cloud && !result.depth.empty()) {
            cv::Mat valid_mask(result.depth.size(), CV_8U);
            for (int h = 0; h < H; ++h)
                for (int w = 0; w < W; ++w)
                    valid_mask.at<uint8_t>(h, w) = (result.depth.at<float>(h, w) > 0.01f &&
                                                     result.depth.at<float>(h, w) <= config_.zfar) ? 255 : 0;

            // Morphological opening: remove isolated pixels (salt-and-pepper noise)
            cv::Mat kernel = cv::getStructuringElement(cv::MORPH_ELLIPSE, cv::Size(3, 3));
            cv::morphologyEx(valid_mask, valid_mask, cv::MORPH_OPEN, kernel);
        }

        result.pointcloud.reserve(H * W);
        for (int h = 0; h < H; ++h) {
            for (int w = 0; w < W; ++w) {
                float depth = result.depth.at<float>(h, w);
                if (depth > 0.01f && depth <= config_.zfar) {
                    if (config_.denoise_cloud) {
                        // Check if this pixel has enough valid neighbors in depth map
                        // Equivalent to radius outlier removal on organized point cloud
                        int neighbors = 0;
                        const int k = 2; // 5x5 window
                        for (int dh = -k; dh <= k && neighbors < 8; ++dh)
                            for (int dw = -k; dw <= k && neighbors < 8; ++dw) {
                                if (dh == 0 && dw == 0) continue;
                                int nh = h + dh, nw = w + dw;
                                if (nh < 0 || nh >= H || nw < 0 || nw >= W) continue;
                                float nd = result.depth.at<float>(nh, nw);
                                if (nd > 0.01f && nd <= config_.zfar &&
                                    std::abs(nd - depth) <= config_.denoise_radius)
                                    ++neighbors;
                            }
                        if (neighbors < 4) continue; // need at least 4 nearby depth-consistent neighbors
                    }
                    float X = (w - intrinsics.cx) * depth / intrinsics.fx;
                    float Y = (h - intrinsics.cy) * depth / intrinsics.fy;
                    float Z = depth;

                    if (intrinsics.hasIRtoRGB()) {
                        const float* R = intrinsics.ir_to_rgb_rot;
                        const float* T = intrinsics.ir_to_rgb_trans;
                        float Xr = R[0]*X + R[1]*Y + R[2]*Z + T[0];
                        float Yr = R[3]*X + R[4]*Y + R[5]*Z + T[1];
                        float Zr = R[6]*X + R[7]*Y + R[8]*Z + T[2];
                        result.pointcloud.emplace_back(Xr * 1000.0f, Yr * 1000.0f, Zr * 1000.0f);
                    } else {
                        result.pointcloud.emplace_back(X * 1000.0f, Y * 1000.0f, Z * 1000.0f);
                    }
                }
            }
        }
    }
    return true;
}

bool FastFoundationStereoEngine::infer(
    const cv::Mat& left, const cv::Mat& right,
    StereoResult& result, bool compute_pointcloud,
    const CameraIntrinsics& intrinsics) {

    if (!initialized_) { std::cerr << "Engine not initialized" << std::endl; return false; }

    result.clear();
    auto total_start = std::chrono::high_resolution_clock::now();

    if (!preprocess(left, right)) return false;
    if (!featureExtract()) return false;
    if (!buildGWCVolume()) return false;
    if (!postProcess()) return false;
    if (!postprocessResult(result, compute_pointcloud ? intrinsics : CameraIntrinsics())) return false;

    auto total_end = std::chrono::high_resolution_clock::now();
    last_timing_.total_ms = std::chrono::duration<float, std::milli>(total_end - total_start).count();
    return true;
}

void FastFoundationStereoEngine::warmup(int iterations) {
    if (!initialized_) return;
    std::cout << "Warming up engine with " << iterations << " iterations..." << std::endl;
    cv::Mat dummy_left(config_.input_height, config_.input_width, CV_8UC3, cv::Scalar(128, 128, 128));
    cv::Mat dummy_right(config_.input_height, config_.input_width, CV_8UC3, cv::Scalar(128, 128, 128));
    StereoResult result;
    for (int i = 0; i < iterations; ++i) infer(dummy_left, dummy_right, result);
    std::cout << "Warmup complete!" << std::endl;
}

} // namespace ff_stereo
