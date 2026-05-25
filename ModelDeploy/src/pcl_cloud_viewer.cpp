#include "pcl_cloud_viewer.h"
#include <pcl/common/common.h>
#include <pcl/io/ply_io.h>
#include <cmath>
#include <iostream>

namespace model_deploy {

PCLCloudViewer::PCLCloudViewer(const PCLCloudViewerConfig& cfg)
    : config_(cfg)
    , current_cloud_(new pcl::PointCloud<pcl::PointXYZRGB>())
{}

PCLCloudViewer::~PCLCloudViewer() {
    close();
}

bool PCLCloudViewer::initialize() {
    try {
        viewer_.reset(new pcl::visualization::PCLVisualizer(config_.window_name));
        viewer_->setBackgroundColor(config_.bg_r, config_.bg_g, config_.bg_b);
        viewer_->addCoordinateSystem(0.3);
        viewer_->initCameraParameters();
        viewer_->setCameraPosition(0, 0, -2, 0, 0, 1, 0, -1, 0);
        initialized_ = true;
        std::cout << "PCL viewer initialized." << std::endl;
        return true;
    } catch (const std::exception& e) {
        std::cerr << "Failed to initialize PCL viewer: " << e.what() << std::endl;
        return false;
    }
}

void PCLCloudViewer::updatePointCloud(
    const std::vector<cv::Point3f>& points,
    const cv::Mat& colors)
{
    if (points.empty() || !initialized_) return;
    if (viewer_->wasStopped()) return;

    auto full_cloud = buildColoredCloud(points, colors);
    if (full_cloud->empty()) return;

    // Compute voxel leaf size adaptively
    Eigen::Vector4f min_pt, max_pt;
    pcl::getMinMax3D(*full_cloud, min_pt, max_pt);
    float vx = max_pt[0] - min_pt[0];
    float vy = max_pt[1] - min_pt[1];
    float vz = max_pt[2] - min_pt[2];
    float volume = vx * vy * vz;
    float leaf = std::cbrt(volume / config_.target_points);
    leaf = std::max(0.001f, std::min(leaf, 0.1f));

    // Downsample
    auto filtered = pcl::PointCloud<pcl::PointXYZRGB>::Ptr(
        new pcl::PointCloud<pcl::PointXYZRGB>());
    voxel_filter_.setInputCloud(full_cloud);
    voxel_filter_.setLeafSize(leaf, leaf, leaf);
    voxel_filter_.filter(*filtered);

    // EMA-smooth Z range for color stability
    float frame_z_min = min_pt[2], frame_z_max = max_pt[2];
    if (frame_z_max > frame_z_min) {
        z_min_ = z_min_ * 0.95f + frame_z_min * 0.05f;
        z_max_ = z_max_ * 0.95f + frame_z_max * 0.05f;
    }

    {
        std::lock_guard<std::mutex> lock(cloud_mutex_);
        *current_cloud_ = *filtered;
    }

    if (!viewer_->updatePointCloud(current_cloud_, config_.cloud_id)) {
        viewer_->addPointCloud(current_cloud_, config_.cloud_id);
    }
    viewer_->setPointCloudRenderingProperties(
        pcl::visualization::PCL_VISUALIZER_POINT_SIZE,
        config_.point_size, config_.cloud_id);
}

void PCLCloudViewer::spinOnce(int spin_time_ms) {
    if (initialized_ && !viewer_->wasStopped()) {
        viewer_->spinOnce(spin_time_ms);
    }
}

bool PCLCloudViewer::wasStopped() const {
    return initialized_ && viewer_->wasStopped();
}

void PCLCloudViewer::close() {
    if (viewer_) {
        viewer_->close();
        viewer_.reset();
    }
    initialized_ = false;
}

bool PCLCloudViewer::savePointCloud(const std::string& path) const {
    std::lock_guard<std::mutex> lock(cloud_mutex_);
    if (!current_cloud_ || current_cloud_->empty()) return false;
    return pcl::io::savePLYFileASCII(path, *current_cloud_) == 0;
}

pcl::PointCloud<pcl::PointXYZRGB>::Ptr
PCLCloudViewer::buildColoredCloud(
    const std::vector<cv::Point3f>& points,
    const cv::Mat& colors)
{
    auto cloud = pcl::PointCloud<pcl::PointXYZRGB>::Ptr(
        new pcl::PointCloud<pcl::PointXYZRGB>());
    cloud->points.reserve(points.size());

    float z_min = z_min_, z_max = z_max_;
    if (z_max <= z_min) z_max = z_min + 1.0f;

    int w = colors.empty() ? 0 : colors.cols;
    int h = colors.empty() ? 0 : colors.rows;

    for (size_t i = 0; i < points.size(); ++i) {
        const auto& p = points[i];
        if (p.z <= 0.0f || p.z > 50.0f) continue;
        float dist2 = p.x * p.x + p.y * p.y + p.z * p.z;
        if (dist2 > 2500.0f) continue;

        pcl::PointXYZRGB pt;
        pt.x = p.x; pt.y = p.y; pt.z = p.z;

        uint8_t r, g, b;
        zColor(p.z, z_min, z_max, r, g, b);

        // If colors image provided, use it as texture overlay (50% blend with Z color)
        if (!colors.empty()) {
            int row = static_cast<int>(i / w);
            int col = static_cast<int>(i % w);
            if (row < h && col < w) {
                cv::Vec3b c = colors.at<cv::Vec3b>(row, col);
                r = static_cast<uint8_t>((r + c[2]) / 2);
                g = static_cast<uint8_t>((g + c[1]) / 2);
                b = static_cast<uint8_t>((b + c[0]) / 2);
            }
        }

        pt.r = r; pt.g = g; pt.b = b;
        cloud->points.push_back(pt);
    }

    cloud->width = cloud->points.size();
    cloud->height = 1;
    cloud->is_dense = false;
    return cloud;
}

void PCLCloudViewer::zColor(float z, float z_min, float z_max,
                            uint8_t& r, uint8_t& g, uint8_t& b) {
    float t = (z - z_min) / (z_max - z_min);
    if (t < 0.0f) t = 0.0f;
    if (t > 1.0f) t = 1.0f;

    // Blue -> Cyan -> Green -> Yellow -> Red
    if (t < 0.25f) {
        float s = t / 0.25f;
        r = 0; g = static_cast<uint8_t>(255 * s); b = 255;
    } else if (t < 0.50f) {
        float s = (t - 0.25f) / 0.25f;
        r = 0; g = 255; b = static_cast<uint8_t>(255 * (1 - s));
    } else if (t < 0.75f) {
        float s = (t - 0.50f) / 0.25f;
        r = static_cast<uint8_t>(255 * s); g = 255; b = 0;
    } else {
        float s = (t - 0.75f) / 0.25f;
        r = 255; g = static_cast<uint8_t>(255 * (1 - s)); b = 0;
    }
}

} // namespace model_deploy
