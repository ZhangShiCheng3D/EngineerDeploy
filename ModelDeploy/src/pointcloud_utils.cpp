#include "pointcloud_utils.h"
#include <iostream>
#include <fstream>
#include <opencv2/imgproc.hpp>
#include <opencv2/imgcodecs.hpp>

namespace model_deploy {

bool savePointCloudPLY(
    const std::vector<cv::Point3f>& points,
    const cv::Mat& colors,
    const std::string& path) {
    
    std::ofstream file(path);
    if (!file.is_open()) {
        std::cerr << "Error: Could not open file for writing: " << path << std::endl;
        return false;
    }

    // Write PLY header
    file << "ply" << std::endl;
    file << "format ascii 1.0" << std::endl;
    file << "element vertex " << points.size() << std::endl;
    file << "property float x" << std::endl;
    file << "property float y" << std::endl;
    file << "property float z" << std::endl;
    
    bool has_colors = !colors.empty();
    if (has_colors) {
        file << "property uchar red" << std::endl;
        file << "property uchar green" << std::endl;
        file << "property uchar blue" << std::endl;
    }
    
    file << "end_header" << std::endl;

    // Write points
    for (size_t i = 0; i < points.size(); ++i) {
        file << points[i].x << " " << points[i].y << " " << points[i].z;
        
        if (has_colors) {
            // colors is BGR format from OpenCV
            int row = static_cast<int>(i / colors.cols);
            int col = static_cast<int>(i % colors.cols);
            if (row < colors.rows && col < colors.cols) {
                cv::Vec3b color = colors.at<cv::Vec3b>(row, col);
                // Write as RGB (PLY standard)
                file << " " << (int)color[2] << " " << (int)color[1] << " " << (int)color[0];
            } else {
                file << " 128 128 128";
            }
        }
        
        file << std::endl;
    }

    file.close();
    std::cout << "Saved point cloud to: " << path << " (" << points.size() << " points)" << std::endl;
    return true;
}

bool saveDisparityVisualization(
    const cv::Mat& disparity,
    const std::string& path) {
    
    if (disparity.empty()) {
        std::cerr << "Error: Empty disparity map" << std::endl;
        return false;
    }

    double min_disp, max_disp;
    cv::minMaxLoc(disparity, &min_disp, &max_disp);
    
    if (max_disp <= 0) {
        std::cerr << "Error: Invalid max disparity" << std::endl;
        return false;
    }

    cv::Mat disp_vis;
    disparity.convertTo(disp_vis, CV_8U, 255.0 / max_disp);
    cv::applyColorMap(disp_vis, disp_vis, cv::COLORMAP_TURBO);
    
    if (cv::imwrite(path, disp_vis)) {
        std::cout << "Saved disparity visualization to: " << path << std::endl;
        return true;
    } else {
        std::cerr << "Error: Failed to save disparity visualization" << std::endl;
        return false;
    }
}

void printUsage(const char* programName) {
    std::cout << "========================================" << std::endl;
    std::cout << "ModelDeploy - Stereo Point Cloud Capture" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    std::cout << "Usage: " << programName << " [options]" << std::endl;
    std::cout << std::endl;
    std::cout << "Required Options:" << std::endl;
    std::cout << "  --feature_engine <path>  Path to feature_runner.engine" << std::endl;
    std::cout << "  --post_engine <path>     Path to post_runner.engine" << std::endl;
    std::cout << std::endl;
    std::cout << "Optional Options:" << std::endl;
    std::cout << "  --intrinsics <path>      Path to camera intrinsics file" << std::endl;
    std::cout << "  --output <path>          Output directory (default: ./output)" << std::endl;
    std::cout << "  --cam_w <int>            Camera width (default: 1280)" << std::endl;
    std::cout << "  --cam_h <int>            Camera height (default: 800)" << std::endl;
    std::cout << "  --cam_fps <int>          Camera FPS (default: 30)" << std::endl;
    std::cout << "  --model_w <int>          Model input width (default: 1280, must be divisible by 32)" << std::endl;
    std::cout << "  --model_h <int>          Model input height (default: 800, must be divisible by 32)" << std::endl;
    std::cout << "  --max_disp <int>         Maximum disparity (default: 192)" << std::endl;
    std::cout << "  --valid_iters <int>      Refinement iterations (default: 8)" << std::endl;
    std::cout << "  --no-fp16                Disable FP16 precision" << std::endl;
    std::cout << "  --gui                    Launch real-time GUI viewer mode" << std::endl;
    std::cout << "  --continuous             Continuously capture and save point clouds" << std::endl;
    std::cout << "  --warmup <int>           Warmup iterations (default: 5)" << std::endl;
    std::cout << "  --benchmark <int>        Run benchmark with N iterations" << std::endl;
    std::cout << "  --help                   Show this help message" << std::endl;
    std::cout << std::endl;
    std::cout << "Intrinsics file format:" << std::endl;
    std::cout << "  Line 1: fx fy cx cy" << std::endl;
    std::cout << "  Line 2: baseline (in meters)" << std::endl;
    std::cout << std::endl;
    std::cout << "Interactive Commands:" << std::endl;
    std::cout << "  [c] Capture stereo frame, run inference, and save PLY" << std::endl;
    std::cout << "  [b] Run benchmark" << std::endl;
    std::cout << "  [q] Quit" << std::endl;
    std::cout << std::endl;
}

bool Arguments::parse(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        
        if (arg == "--help" || arg == "-h") {
            return false;
        } else if (arg == "--feature_engine" && i + 1 < argc) {
            feature_engine = argv[++i];
        } else if (arg == "--post_engine" && i + 1 < argc) {
            post_engine = argv[++i];
        } else if (arg == "--intrinsics" && i + 1 < argc) {
            intrinsics_file = argv[++i];
        } else if (arg == "--output" && i + 1 < argc) {
            output_dir = argv[++i];
        } else if (arg == "--cam_w" && i + 1 < argc) {
            camera_width = std::stoi(argv[++i]);
        } else if (arg == "--cam_h" && i + 1 < argc) {
            camera_height = std::stoi(argv[++i]);
        } else if (arg == "--cam_fps" && i + 1 < argc) {
            camera_fps = std::stoi(argv[++i]);
        } else if (arg == "--model_w" && i + 1 < argc) {
            model_width = std::stoi(argv[++i]);
        } else if (arg == "--model_h" && i + 1 < argc) {
            model_height = std::stoi(argv[++i]);
        } else if (arg == "--max_disp" && i + 1 < argc) {
            max_disp = std::stoi(argv[++i]);
        } else if (arg == "--valid_iters" && i + 1 < argc) {
            valid_iters = std::stoi(argv[++i]);
        } else if (arg == "--warmup" && i + 1 < argc) {
            warmup_iters = std::stoi(argv[++i]);
        } else if (arg == "--benchmark" && i + 1 < argc) {
            benchmark_iters = std::stoi(argv[++i]);
        } else if (arg == "--no-fp16") {
            use_fp16 = false;
        } else if (arg == "--gui") {
            gui_mode = true;
        } else if (arg == "--continuous") {
            continuous = true;
        } else if (arg == "--zfar" && i + 1 < argc) {
            zfar = std::stof(argv[++i]);
        } else if (arg == "--no-denoise") {
            no_denoise = true;
        } else {
            std::cerr << "Unknown argument: " << arg << std::endl;
            return false;
        }
    }
    
    // Validate required arguments
    if (feature_engine.empty() || post_engine.empty()) {
        std::cerr << "Error: --feature_engine and --post_engine are required" << std::endl;
        return false;
    }
    
    // Validate dimensions
    if (model_height % 32 != 0 || model_width % 32 != 0) {
        std::cerr << "Error: Model dimensions must be divisible by 32. Got " 
                  << model_width << "x" << model_height << std::endl;
        return false;
    }
    
    return true;
}

} // namespace model_deploy
