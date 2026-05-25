#include "gui_viewer.h"
#include "pointcloud_utils.h"
#include <opencv2/imgproc.hpp>
#include <iostream>
#include <iomanip>
#include <sstream>

#ifdef _WIN32
#include <windows.h>
#else
#include <sys/stat.h>
#endif

namespace model_deploy {

// --- generateDisparityColormap ---

cv::Mat generateDisparityColormap(const cv::Mat& disparity) {
    cv::Mat disp_vis;
    double minVal, maxVal;
    cv::minMaxLoc(disparity, &minVal, &maxVal);
    double scale = maxVal > 0 ? 255.0 / maxVal : 1.0;
    disparity.convertTo(disp_vis, CV_8UC1, scale);
    cv::applyColorMap(disp_vis, disp_vis, cv::COLORMAP_TURBO);
    // invalid pixels (disp <= 0) → black
    cv::Mat mask = disparity <= 0;
    disp_vis.setTo(cv::Scalar(0, 0, 0), mask);
    return disp_vis;
}

// --- GUIOrchestrator ---

GUIOrchestrator::GUIOrchestrator(const GUIOrchestratorConfig& cfg)
    : config_(cfg)
{}

GUIOrchestrator::~GUIOrchestrator() {
    close();
}

bool GUIOrchestrator::initialize(cv::Size image_size) {
    image_size_ = image_size;
    display_size_.width  = image_size.width / config_.display_scale;
    display_size_.height = image_size.height / config_.display_scale;

    cv::namedWindow(config_.left_window,  cv::WINDOW_NORMAL);
    cv::namedWindow(config_.right_window, cv::WINDOW_NORMAL);
    cv::namedWindow(config_.disp_window,  cv::WINDOW_NORMAL);
    cv::resizeWindow(config_.left_window,  display_size_.width, display_size_.height);
    cv::resizeWindow(config_.right_window, display_size_.width, display_size_.height);
    cv::resizeWindow(config_.disp_window,  display_size_.width, display_size_.height);

    if (!pcl_viewer_.initialize()) {
        std::cerr << "Failed to initialize PCL 3D viewer" << std::endl;
        return false;
    }
    return true;
}

void GUIOrchestrator::update(
    const cv::Mat& left, const cv::Mat& right,
    const cv::Mat& disparity,
    const std::vector<cv::Point3f>& pointcloud,
    const cv::Mat& pointcloud_colors)
{
    // Deep copy for caching
    left.copyTo(cached_left_);
    right.copyTo(cached_right_);
    disparity.copyTo(cached_disparity_);
    cached_pointcloud_ = pointcloud;
    cached_colors_ = pointcloud_colors.clone();

    // Show left/right (invert for better IR viewing: Y8 was converted to BGR gray)
    cv::imshow(config_.left_window,  cached_left_);
    cv::imshow(config_.right_window, cached_right_);

    // Disparity colormap
    cv::Mat disp_vis = generateDisparityColormap(disparity);
    cv::imshow(config_.disp_window, disp_vis);

    // 3D point cloud
    pcl_viewer_.updatePointCloud(pointcloud, pointcloud_colors);
}

int GUIOrchestrator::processEvents() {
    pcl_viewer_.spinOnce(1);
    int key = cv::waitKey(1);
    return (key >= 0) ? key : -1;
}

bool GUIOrchestrator::allWindowsOpen() const {
    return !pcl_viewer_.wasStopped() &&
           cv::getWindowProperty(config_.left_window, cv::WND_PROP_VISIBLE) >= 0 &&
           cv::getWindowProperty(config_.right_window, cv::WND_PROP_VISIBLE) >= 0 &&
           cv::getWindowProperty(config_.disp_window, cv::WND_PROP_VISIBLE) >= 0;
}

bool GUIOrchestrator::saveCurrent(const std::string& output_dir, int capture_index) {
    if (cached_left_.empty()) return false;

    std::stringstream ss;
    ss << output_dir << "/capture_" << std::setfill('0') << std::setw(4) << capture_index;
    std::string prefix = ss.str();

#ifdef _WIN32
    CreateDirectoryA(output_dir.c_str(), nullptr);
#else
    mkdir(output_dir.c_str(), 0755);
#endif

    cv::imwrite(prefix + "_left.png", cached_left_);
    cv::imwrite(prefix + "_right.png", cached_right_);
    saveDisparityVisualization(cached_disparity_, prefix + "_disparity.png");
    pcl_viewer_.savePointCloud(prefix + "_pointcloud.ply");

    std::cout << "[Save] " << prefix << "_*" << std::endl;
    return true;
}

void GUIOrchestrator::close() {
    pcl_viewer_.close();
    cv::destroyWindow(config_.left_window);
    cv::destroyWindow(config_.right_window);
    cv::destroyWindow(config_.disp_window);
}

} // namespace model_deploy
