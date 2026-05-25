#pragma once

#include "pcl_cloud_viewer.h"
#include <opencv2/core.hpp>
#include <opencv2/highgui.hpp>
#include <string>
#include <vector>

namespace model_deploy {

struct GUIOrchestratorConfig {
    std::string left_window   = "Left IR (Orbbec)";
    std::string right_window  = "Right IR (Orbbec)";
    std::string disp_window   = "Disparity (TURBO)";
    int display_scale = 2;  // downscale factor for display if images are too large
};

class GUIOrchestrator {
public:
    explicit GUIOrchestrator(const GUIOrchestratorConfig& cfg = {});
    ~GUIOrchestrator();

    GUIOrchestrator(const GUIOrchestrator&) = delete;
    GUIOrchestrator& operator=(const GUIOrchestrator&) = delete;

    bool initialize(cv::Size image_size);

    void update(const cv::Mat& left, const cv::Mat& right,
                const cv::Mat& disparity,
                const std::vector<cv::Point3f>& pointcloud,
                const cv::Mat& pointcloud_colors);

    int  processEvents();  // returns key code or -1

    bool allWindowsOpen() const;

    bool saveCurrent(const std::string& output_dir, int capture_index);

    void close();

    bool isContinuousMode() const { return continuous_mode_; }
    void setContinuousMode(bool v) { continuous_mode_ = v; }
    bool isPendingCapture() const { return single_capture_triggered_; }
    void setPendingCapture(bool v) { single_capture_triggered_ = v; }

private:
    cv::Mat buildDisparityOverlay(const cv::Mat& disparity);

    GUIOrchestratorConfig config_;
    cv::Size image_size_;
    cv::Size display_size_;

    // Cached last frame for save / redisplay
    cv::Mat cached_left_, cached_right_, cached_disparity_;
    std::vector<cv::Point3f> cached_pointcloud_;
    cv::Mat cached_colors_;

    PCLCloudViewer pcl_viewer_;

    bool continuous_mode_ = false;
    bool single_capture_triggered_ = false;
};

cv::Mat generateDisparityColormap(const cv::Mat& disparity);

} // namespace model_deploy
