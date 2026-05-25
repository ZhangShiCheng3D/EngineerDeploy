#pragma once

#include <opencv2/core.hpp>
#include <string>
#include <vector>

namespace model_deploy {

/**
 * @brief Save point cloud to PLY file with optional colors
 * 
 * @param points 3D points
 * @param colors Corresponding colors (CV_8UC3, BGR order). Can be empty.
 * @param path Output file path
 * @return true if successful
 */
bool savePointCloudPLY(
    const std::vector<cv::Point3f>& points,
    const cv::Mat& colors,
    const std::string& path);

/**
 * @brief Save disparity visualization as color map
 * 
 * @param disparity Disparity map (CV_32F)
 * @param path Output file path
 * @return true if successful
 */
bool saveDisparityVisualization(
    const cv::Mat& disparity,
    const std::string& path);

/**
 * @brief Print usage information
 */
void printUsage(const char* programName);

/**
 * @brief Parse command line arguments
 */
struct Arguments {
    std::string feature_engine;
    std::string post_engine;
    std::string intrinsics_file;
    std::string output_dir = "./output";
    int camera_width = 1280;
    int camera_height = 800;
    int camera_fps = 30;
    int model_height = 800;
    int model_width = 1280;
    int max_disp = 192;
    int valid_iters = 8;
    bool use_fp16 = true;
    bool gui_mode = false;
    bool continuous = false;
    int warmup_iters = 5;
    int benchmark_iters = 0;
    float zfar = 100.0f;
    bool no_denoise = false;
    
    bool parse(int argc, char** argv);
};

} // namespace model_deploy
