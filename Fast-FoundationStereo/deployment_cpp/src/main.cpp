/**
 * Fast-FoundationStereo TensorRT C++ Demo
 * 
 * Command-line interface for stereo matching inference
 */

#include "ff_stereo_engine.h"
#include <opencv2/opencv.hpp>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <chrono>

using namespace ff_stereo;

// Print usage information
void printUsage(const char* programName) {
    std::cout << "Usage: " << programName << " [options]" << std::endl;
    std::cout << std::endl;
    std::cout << "Options:" << std::endl;
    std::cout << "  --feature_engine <path>  Path to feature_runner.engine (required)" << std::endl;
    std::cout << "  --post_engine <path>     Path to post_runner.engine (required)" << std::endl;
    std::cout << "  --left <path>            Path to left image (required)" << std::endl;
    std::cout << "  --right <path>           Path to right image (required)" << std::endl;
    std::cout << "  --intrinsics <path>      Path to intrinsics file (optional)" << std::endl;
    std::cout << "  --output <path>          Output directory for results (default: ./output)" << std::endl;
    std::cout << "  --height <int>           Input height (default: 800, must be divisible by 32)" << std::endl;
    std::cout << "  --width <int>            Input width (default: 1280, must be divisible by 32)" << std::endl;
    std::cout << "  --max_disp <int>         Maximum disparity (default: 192)" << std::endl;
    std::cout << "  --valid_iters <int>      Number of refinement iterations (default: 8)" << std::endl;
    std::cout << "  --fp16                   Use FP16 precision (default: true)" << std::endl;
    std::cout << "  --warmup <int>           Number of warmup iterations (default: 5)" << std::endl;
    std::cout << "  --benchmark <int>        Run benchmark with N iterations" << std::endl;
    std::cout << "  --no-fp16                Disable FP16 precision" << std::endl;
    std::cout << "  --help                   Show this help message" << std::endl;
    std::cout << std::endl;
    std::cout << "Intrinsics file format:" << std::endl;
    std::cout << "  Line 1: fx fy cx cy (focal lengths and principal point)" << std::endl;
    std::cout << "  Line 2: baseline (in meters)" << std::endl;
}

// Parse command line arguments
struct Arguments {
    std::string feature_engine;
    std::string post_engine;
    std::string left_image;
    std::string right_image;
    std::string intrinsics_file;
    std::string output_dir = "./output";
    int height = 800;
    int width = 1280;
    int max_disp = 192;
    int valid_iters = 8;
    bool use_fp16 = true;
    int warmup_iters = 5;
    int benchmark_iters = 0;
    
    bool parse(int argc, char** argv);
};

bool Arguments::parse(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "--help" || arg == "-h") {
            return false;
        } else if (arg == "--feature_engine" && i + 1 < argc) {
            feature_engine = argv[++i];
        } else if (arg == "--post_engine" && i + 1 < argc) {
            post_engine = argv[++i];
        } else if (arg == "--left" && i + 1 < argc) {
            left_image = argv[++i];
        } else if (arg == "--right" && i + 1 < argc) {
            right_image = argv[++i];
        } else if (arg == "--intrinsics" && i + 1 < argc) {
            intrinsics_file = argv[++i];
        } else if (arg == "--output" && i + 1 < argc) {
            output_dir = argv[++i];
        } else if (arg == "--height" && i + 1 < argc) {
            height = std::stoi(argv[++i]);
        } else if (arg == "--width" && i + 1 < argc) {
            width = std::stoi(argv[++i]);
        } else if (arg == "--max_disp" && i + 1 < argc) {
            max_disp = std::stoi(argv[++i]);
        } else if (arg == "--valid_iters" && i + 1 < argc) {
            valid_iters = std::stoi(argv[++i]);
        } else if (arg == "--warmup" && i + 1 < argc) {
            warmup_iters = std::stoi(argv[++i]);
        } else if (arg == "--benchmark" && i + 1 < argc) {
            benchmark_iters = std::stoi(argv[++i]);
        } else if (arg == "--fp16") {
            use_fp16 = true;
        } else if (arg == "--no-fp16") {
            use_fp16 = false;
        } else {
            std::cerr << "Unknown argument: " << arg << std::endl;
            return false;
        }
    }
    
    // Validate required arguments
    if (feature_engine.empty() || post_engine.empty() || 
        left_image.empty() || right_image.empty()) {
        std::cerr << "Error: Missing required arguments" << std::endl;
        return false;
    }
    
    return true;
}

// Load intrinsics from file
CameraIntrinsics loadIntrinsics(const std::string& path) {
    CameraIntrinsics intrinsics;
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Warning: Could not open intrinsics file: " << path << std::endl;
        return intrinsics;
    }
    
    file >> intrinsics.fx >> intrinsics.fy >> intrinsics.cx >> intrinsics.cy;
    file >> intrinsics.baseline;
    
    file.close();
    
    std::cout << "Loaded intrinsics:" << std::endl;
    std::cout << "  fx=" << intrinsics.fx << ", fy=" << intrinsics.fy;
    std::cout << ", cx=" << intrinsics.cx << ", cy=" << intrinsics.cy << std::endl;
    std::cout << "  baseline=" << intrinsics.baseline << "m" << std::endl;
    
    return intrinsics;
}

// Visualize disparity
void visualizeDisparity(const cv::Mat& disparity, const std::string& output_path) {
    double min_disp, max_disp;
    cv::minMaxLoc(disparity, &min_disp, &max_disp);
    
    cv::Mat disp_vis;
    disparity.convertTo(disp_vis, CV_8U, 255.0 / max_disp);
    cv::applyColorMap(disp_vis, disp_vis, cv::COLORMAP_TURBO);
    
    cv::imwrite(output_path, disp_vis);
    std::cout << "Saved disparity visualization to: " << output_path << std::endl;
}

// Save point cloud to PLY file
void savePointCloud(const std::vector<cv::Point3f>& points, 
                    const cv::Mat& colors,
                    const std::string& path) {
    std::ofstream file(path);
    if (!file.is_open()) {
        std::cerr << "Error: Could not write point cloud to: " << path << std::endl;
        return;
    }
    
    // Write PLY header
    file << "ply" << std::endl;
    file << "format ascii 1.0" << std::endl;
    file << "element vertex " << points.size() << std::endl;
    file << "property float x" << std::endl;
    file << "property float y" << std::endl;
    file << "property float z" << std::endl;
    if (!colors.empty()) {
        file << "property uchar red" << std::endl;
        file << "property uchar green" << std::endl;
        file << "property uchar blue" << std::endl;
    }
    file << "end_header" << std::endl;
    
    // Write points
    for (size_t i = 0; i < points.size(); ++i) {
        file << points[i].x << " " << points[i].y << " " << points[i].z;
        if (!colors.empty()) {
            cv::Vec3b color = colors.at<cv::Vec3b>(i / colors.cols, i % colors.cols);
            file << " " << (int)color[2] << " " << (int)color[1] << " " << (int)color[0];
        }
        file << std::endl;
    }
    
    file.close();
    std::cout << "Saved point cloud to: " << path << " (" << points.size() << " points)" << std::endl;
}

// Run benchmark
void runBenchmark(FastFoundationStereoEngine& engine, 
                  const cv::Mat& left, const cv::Mat& right,
                  int iterations) {
    std::cout << std::endl;
    std::cout << "========== Benchmark Mode ==========" << std::endl;
    std::cout << "Running " << iterations << " iterations..." << std::endl;
    
    std::vector<float> times;
    times.reserve(iterations);
    
    StereoResult result;
    for (int i = 0; i < iterations; ++i) {
        auto start = std::chrono::high_resolution_clock::now();
        engine.infer(left, right, result);
        auto end = std::chrono::high_resolution_clock::now();
        
        float ms = std::chrono::duration<float, std::milli>(end - start).count();
        times.push_back(ms);
    }
    
    // Calculate statistics
    float sum = 0.0f, min_time = times[0], max_time = times[0];
    for (float t : times) {
        sum += t;
        min_time = std::min(min_time, t);
        max_time = std::max(max_time, t);
    }
    float mean = sum / iterations;
    
    // Standard deviation
    float sq_sum = 0.0f;
    for (float t : times) {
        sq_sum += (t - mean) * (t - mean);
    }
    float std_dev = std::sqrt(sq_sum / iterations);
    
    // Percentiles
    std::sort(times.begin(), times.end());
    float p50 = times[iterations / 2];
    float p90 = times[static_cast<int>(iterations * 0.9)];
    float p99 = times[static_cast<int>(iterations * 0.99)];
    
    std::cout << std::endl;
    std::cout << "Results:" << std::endl;
    std::cout << "  Mean:   " << mean << " ms (" << 1000.0f / mean << " FPS)" << std::endl;
    std::cout << "  Median: " << p50 << " ms" << std::endl;
    std::cout << "  Min:    " << min_time << " ms" << std::endl;
    std::cout << "  Max:    " << max_time << " ms" << std::endl;
    std::cout << "  Std:    " << std_dev << " ms" << std::endl;
    std::cout << "  P90:    " << p90 << " ms" << std::endl;
    std::cout << "  P99:    " << p99 << " ms" << std::endl;
    std::cout << "===================================" << std::endl;
}

int main(int argc, char** argv) {
    // Parse arguments
    Arguments args;
    if (!args.parse(argc, argv)) {
        printUsage(argv[0]);
        return 1;
    }
    
    std::cout << "========================================" << std::endl;
    std::cout << "Fast-FoundationStereo TensorRT C++ Demo" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    
    // Validate input size
    if (args.height % 32 != 0 || args.width % 32 != 0) {
        std::cerr << "Error: Height and width must be divisible by 32" << std::endl;
        return 1;
    }
    
    // Load images
    std::cout << "Loading images..." << std::endl;
    cv::Mat left = cv::imread(args.left_image);
    cv::Mat right = cv::imread(args.right_image);
    
    if (left.empty() || right.empty()) {
        std::cerr << "Error: Failed to load input images" << std::endl;
        return 1;
    }
    
    std::cout << "  Left:  " << left.cols << "x" << left.rows << std::endl;
    std::cout << "  Right: " << right.cols << "x" << right.rows << std::endl;
    
    // Load intrinsics if provided
    CameraIntrinsics intrinsics;
    if (!args.intrinsics_file.empty()) {
        intrinsics = loadIntrinsics(args.intrinsics_file);
    }
    
    // Configure engine
    StereoConfig config;
    config.input_height = args.height;
    config.input_width = args.width;
    config.max_disp = args.max_disp;
    config.valid_iters = args.valid_iters;
    config.use_fp16 = args.use_fp16;
    config.updateDerived();
    
    // Initialize engine
    std::cout << std::endl;
    FastFoundationStereoEngine engine;
    if (!engine.initialize(args.feature_engine, args.post_engine, config)) {
        std::cerr << "Error: Failed to initialize engine" << std::endl;
        return 1;
    }
    
    // Warmup
    if (args.warmup_iters > 0) {
        engine.warmup(args.warmup_iters);
    }
    
    // Benchmark mode
    if (args.benchmark_iters > 0) {
        runBenchmark(engine, left, right, args.benchmark_iters);
        return 0;
    }
    
    // Run inference
    std::cout << std::endl;
    std::cout << "Running inference..." << std::endl;
    
    StereoResult result;
    bool has_intrinsics = intrinsics.valid();
    bool success = engine.infer(left, right, result, has_intrinsics, intrinsics);
    
    if (!success) {
        std::cerr << "Error: Inference failed" << std::endl;
        return 1;
    }
    
    // Print timing
    const auto& timing = engine.getLastTiming();
    std::cout << std::endl;
    std::cout << "Timing breakdown:" << std::endl;
    std::cout << "  Preprocess:       " << timing.preprocess_ms << " ms" << std::endl;
    std::cout << "  Feature extract:  " << timing.feature_extract_ms << " ms" << std::endl;
    std::cout << "  GWC volume:       " << timing.gwc_volume_ms << " ms" << std::endl;
    std::cout << "  Post process:     " << timing.post_process_ms << " ms" << std::endl;
    std::cout << "  Total:            " << timing.total_ms << " ms (" << 1000.0f / timing.total_ms << " FPS)" << std::endl;
    
    // Create output directory
    cv::utils::fs::createDirectory(args.output_dir);
    
    // Save results
    std::cout << std::endl;
    std::cout << "Saving results to: " << args.output_dir << std::endl;
    
    // Save disparity
    std::string disp_path = args.output_dir + "/disparity.npy";
    cv::FileStorage fs(disp_path + ".yml", cv::FileStorage::WRITE);
    fs << "disparity" << result.disparity;
    fs.release();
    
    // Save visualization
    visualizeDisparity(result.disparity, args.output_dir + "/disparity_vis.png");
    
    // Save depth and point cloud if available
    if (has_intrinsics && !result.depth.empty()) {
        cv::FileStorage fs_depth(args.output_dir + "/depth.yml", cv::FileStorage::WRITE);
        fs_depth << "depth" << result.depth;
        fs_depth.release();
        
        if (!result.pointcloud.empty()) {
            savePointCloud(result.pointcloud, left, args.output_dir + "/pointcloud.ply");
        }
    }
    
    std::cout << std::endl;
    std::cout << "Done!" << std::endl;
    
    return 0;
}
