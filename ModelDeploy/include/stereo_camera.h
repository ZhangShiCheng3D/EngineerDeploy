#pragma once

#include <libobsensor/ObSensor.hpp>
#include <opencv2/core.hpp>
#include <string>
#include <memory>
#include <utility>
#include "ff_stereo_engine.h"

namespace model_deploy {

/**
 * @brief Aligned stereo frame pair with timestamp info
 */
struct StereoFramePair {
    cv::Mat left;           // Left image (CV_8UC3, BGR)
    cv::Mat right;          // Right image (CV_8UC3, BGR)
    uint64_t timestamp_us;  // Hardware timestamp in microseconds
    bool valid = false;     // Whether both frames are valid

    void clear() {
        left.release();
        right.release();
        timestamp_us = 0;
        valid = false;
    }
};

/**
 * @brief Orbbec stereo camera wrapper
 * 
 * Provides time-synchronized left/right IR image capture.
 */
class StereoCamera {
public:
    StereoCamera();
    ~StereoCamera();

    // Disable copy, enable move
    StereoCamera(const StereoCamera&) = delete;
    StereoCamera& operator=(const StereoCamera&) = delete;
    StereoCamera(StereoCamera&&) noexcept;
    StereoCamera& operator=(StereoCamera&&) noexcept;

    /**
     * @brief Initialize and start the camera with specified resolution
     * 
     * @param width Desired image width
     * @param height Desired image height
     * @param fps Frames per second
     * @return true if successful
     */
    bool initialize(int width = 1280, int height = 800, int fps = 30);

    /**
     * @brief Check if camera is running
     */
    bool isRunning() const { return running_; }

    /**
     * @brief Get the actual resolution being used
     */
    cv::Size getResolution() const { return actual_resolution_; }

    /**
     * @brief Capture a time-synchronized stereo frame pair
     * 
     * @param timeout_ms Timeout in milliseconds
     * @return StereoFramePair containing left/right images
     */
    StereoFramePair captureStereoFrame(int timeout_ms = 1000);

    /**
     * @brief Warm up the camera stream by discarding initial frames
     * 
     * @param count Number of frames to discard
     */
    void warmup(int count = 5);

    /**
     * @brief Stop the camera and release resources
     */
    void stop();

    /**
     * @brief Get device information string
     */
    std::string getDeviceInfo() const { return device_info_; }

    /**
     * @brief Get camera intrinsics from the device (fx, fy, cx, cy, baseline)
     *
     * Returns zero-initialized struct if pipeline is not running.
     */
    ff_stereo::CameraIntrinsics getIntrinsics();

    /**
     * @brief Get left-IR to RGB extrinsics (rotation + translation)
     *
     * @param rot Output rotation matrix (row-major 3x3)
     * @param trans Output translation vector in meters
     * @return true if extrinsics are available, false if no RGB sensor
     */
    bool getIRtoRGBExtrinsics(float rot[9], float trans[3]);

private:
    std::shared_ptr<ob::Device> device_;
    std::shared_ptr<ob::Pipeline> pipeline_;
    std::shared_ptr<ob::Config> config_;

    bool running_ = false;
    bool has_left_ir_ = false;
    bool has_right_ir_ = false;
    bool has_color_ = false;
    cv::Size actual_resolution_;
    std::string device_info_;

    std::shared_ptr<ob::StreamProfile> selectProfile(
        OBSensorType sensorType, int targetW, int targetH, 
        int targetFps, OBFormat targetFormat);
};

} // namespace model_deploy
