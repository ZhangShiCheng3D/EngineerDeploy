/**
 * Fast-FoundationStereo TensorRT Inference Engine
 * 
 * High-performance C++ inference engine for real-time stereo matching
 */

#pragma once

#include <NvInfer.h>
#include <cuda_runtime.h>
#include <string>
#include <vector>
#include <memory>
#include <opencv2/core.hpp>

namespace ff_stereo {

// Configuration structure
struct StereoConfig {
    int input_height = 800;           // Input image height (must be divisible by 32)
    int input_width = 1280;           // Input image width (must be divisible by 32)
    int max_disp = 192;               // Maximum disparity
    int num_groups = 8;               // Number of groups for GWC
    int valid_iters = 8;              // Number of GRU refinement iterations
    bool use_fp16 = true;             // Use FP16 precision
    bool normalize_gwc = true;        // Normalize features in GWC
    int batch_size = 1;               // Batch size for inference
    bool denoise_cloud = true;        // Radius outlier removal (matches Python default)
    float zfar = 100.0f;              // Max depth in meters (matches Python default)
    int denoise_nb_points = 30;       // Min neighbors for radius outlier removal
    float denoise_radius = 0.03f;     // Radius for outlier removal (meters)
    
    // Derived parameters
    int disp_range;                   // max_disp // 4
    int feat_height;                  // input_height // 4
    int feat_width;                   // input_width // 4
    
    void updateDerived() {
        disp_range = max_disp / 4;
        feat_height = input_height / 4;
        feat_width = input_width / 4;
    }
};

// Inference result structure
struct StereoResult {
    cv::Mat disparity;                // Disparity map (CV_32F)
    cv::Mat depth;                    // Depth map in meters (if intrinsics provided)
    std::vector<cv::Point3f> pointcloud; // 3D point cloud (if intrinsics provided)
    
    void clear() {
        disparity.release();
        depth.release();
        pointcloud.clear();
    }
};

// Camera intrinsics structure
struct CameraIntrinsics {
    float fx, fy;                     // Focal lengths
    float cx, cy;                     // Principal point
    float baseline;                   // Baseline in meters (for disparity to depth conversion)

    // Left-IR → RGB extrinsics (identity = no transform)
    float ir_to_rgb_rot[9] = {1,0,0, 0,1,0, 0,0,1};
    float ir_to_rgb_trans[3] = {0,0,0};  // meters

    CameraIntrinsics() : fx(0), fy(0), cx(0), cy(0), baseline(0) {}

    bool valid() const {
        return fx > 0 && fy > 0 && baseline > 0;
    }

    bool hasIRtoRGB() const {
        return ir_to_rgb_trans[0] != 0.0f || ir_to_rgb_trans[1] != 0.0f || ir_to_rgb_trans[2] != 0.0f ||
               ir_to_rgb_rot[0] != 1.0f || ir_to_rgb_rot[4] != 1.0f || ir_to_rgb_rot[8] != 1.0f;
    }
};

// Logger for TensorRT
class Logger : public nvinfer1::ILogger {
public:
    void log(Severity severity, const char* msg) noexcept override;
    void setSeverity(Severity severity) { min_severity_ = severity; }
    
private:
    Severity min_severity_ = Severity::kWARNING;
};

/**
 * Main inference engine class
 */
class FastFoundationStereoEngine {
public:
    FastFoundationStereoEngine();
    ~FastFoundationStereoEngine();
    
    // Disable copy, enable move
    FastFoundationStereoEngine(const FastFoundationStereoEngine&) = delete;
    FastFoundationStereoEngine& operator=(const FastFoundationStereoEngine&) = delete;
    FastFoundationStereoEngine(FastFoundationStereoEngine&&) noexcept;
    FastFoundationStereoEngine& operator=(FastFoundationStereoEngine&&) noexcept;
    
    /**
     * Initialize the engine with TensorRT engine files
     * 
     * @param feature_engine_path: Path to feature_runner.engine
     * @param post_engine_path: Path to post_runner.engine
     * @param config: Stereo configuration
     * @return: true if successful
     */
    bool initialize(
        const std::string& feature_engine_path,
        const std::string& post_engine_path,
        const StereoConfig& config);
    
    /**
     * Run inference on a stereo pair
     * 
     * @param left: Left image (CV_8UC3, RGB order)
     * @param right: Right image (CV_8UC3, RGB order)
     * @param result: Output structure to store results
     * @param compute_pointcloud: Whether to compute 3D point cloud
     * @param intrinsics: Camera intrinsics (required for depth/pointcloud)
     * @return: true if successful
     */
    bool infer(
        const cv::Mat& left,
        const cv::Mat& right,
        StereoResult& result,
        bool compute_pointcloud = false,
        const CameraIntrinsics& intrinsics = CameraIntrinsics());
    
    /**
     * Warm up the engine (run a few dummy inferences)
     */
    void warmup(int iterations = 5);
    
    /**
     * Get timing information from last inference
     */
    struct TimingInfo {
        float preprocess_ms = 0.0f;
        float feature_extract_ms = 0.0f;
        float gwc_volume_ms = 0.0f;
        float post_process_ms = 0.0f;
        float total_ms = 0.0f;
    };
    const TimingInfo& getLastTiming() const { return last_timing_; }
    
    /**
     * Check if engine is initialized
     */
    bool isInitialized() const { return initialized_; }
    
    /**
     * Get configuration
     */
    const StereoConfig& getConfig() const { return config_; }
    
    /**
     * Release all resources
     */
    void release();

private:
    // TensorRT components
    Logger logger_;
    nvinfer1::IRuntime* runtime_ = nullptr;
    nvinfer1::ICudaEngine* feature_engine_ = nullptr;
    nvinfer1::ICudaEngine* post_engine_ = nullptr;
    nvinfer1::IExecutionContext* feature_context_ = nullptr;
    nvinfer1::IExecutionContext* post_context_ = nullptr;
    
    // Configuration
    StereoConfig config_;
    bool initialized_ = false;
    
    // GPU buffers
    struct DeviceBuffers {
        // Input images
        float* d_left = nullptr;
        float* d_right = nullptr;
        
        // Feature maps from feature_runner
        float* d_feat_left_04 = nullptr;   // 1/4 resolution
        float* d_feat_left_08 = nullptr;   // 1/8 resolution
        float* d_feat_left_16 = nullptr;   // 1/16 resolution
        float* d_feat_left_32 = nullptr;   // 1/32 resolution
        float* d_feat_right_04 = nullptr;  // Right image features at 1/4
        float* d_stem_2x = nullptr;        // Stem features at 1/2
        
        // GWC Volume (computed in FP32, converted to FP16 for TRT)
        float* d_gwc_volume = nullptr;     // FP32 for CUDA kernel computation
        void*  d_gwc_volume_fp16 = nullptr; // FP16 for TRT engine input
        
        // Output disparity
        float* d_disparity = nullptr;
        
        // Feature map sizes
        size_t feat_04_size = 0;
        size_t feat_08_size = 0;
        size_t feat_16_size = 0;
        size_t feat_32_size = 0;
        size_t stem_2x_size = 0;
        size_t gwc_volume_size = 0;        // FP32 size
        size_t gwc_volume_fp16_size = 0;  // FP16 size
    } buffers_;
    
    // Timing
    TimingInfo last_timing_;
    cudaStream_t stream_ = nullptr;
    
    // Internal methods
    bool allocateBuffers();
    void freeBuffers();
    bool loadEngine(const std::string& path, nvinfer1::ICudaEngine** engine, 
                    nvinfer1::IExecutionContext** context);
    bool preprocess(const cv::Mat& left, const cv::Mat& right);
    bool featureExtract();
    bool buildGWCVolume();
    bool postProcess();
    bool postprocessResult(StereoResult& result, const CameraIntrinsics& intrinsics);
    
    // Helper to get tensor names
    std::vector<std::string> getTensorNames(nvinfer1::ICudaEngine* engine, 
                                             nvinfer1::TensorIOMode mode);
};

} // namespace ff_stereo
