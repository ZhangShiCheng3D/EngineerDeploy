#pragma once

#include <pcl/point_cloud.h>
#include <pcl/point_types.h>
#include <pcl/visualization/pcl_visualizer.h>
#include <pcl/filters/voxel_grid.h>
#include <opencv2/core.hpp>
#include <string>
#include <vector>
#include <mutex>
#include <memory>

namespace model_deploy {

struct PCLCloudViewerConfig {
    int    target_points = 50000;
    int    point_size    = 2;
    std::string window_name = "3D Point Cloud";
    std::string cloud_id   = "stereo_cloud";
    float  bg_r = 0.05f, bg_g = 0.05f, bg_b = 0.10f;
};

class PCLCloudViewer {
public:
    explicit PCLCloudViewer(const PCLCloudViewerConfig& cfg = {});
    ~PCLCloudViewer();

    PCLCloudViewer(const PCLCloudViewer&) = delete;
    PCLCloudViewer& operator=(const PCLCloudViewer&) = delete;

    bool initialize();

    void updatePointCloud(const std::vector<cv::Point3f>& points,
                          const cv::Mat& colors = cv::Mat());

    void spinOnce(int spin_time_ms = 1);

    bool wasStopped() const;
    void close();

    bool savePointCloud(const std::string& path) const;

private:
    pcl::PointCloud<pcl::PointXYZRGB>::Ptr
    buildColoredCloud(const std::vector<cv::Point3f>& points,
                      const cv::Mat& colors);

    static void zColor(float z, float z_min, float z_max,
                       uint8_t& r, uint8_t& g, uint8_t& b);

    pcl::visualization::PCLVisualizer::Ptr viewer_;
    PCLCloudViewerConfig config_;
    pcl::PointCloud<pcl::PointXYZRGB>::Ptr current_cloud_;
    pcl::VoxelGrid<pcl::PointXYZRGB> voxel_filter_;
    mutable std::mutex cloud_mutex_;
    bool initialized_ = false;
    float z_min_ = 0.0f, z_max_ = 5.0f;
};

} // namespace model_deploy
