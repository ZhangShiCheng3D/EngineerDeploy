#include "stereo_camera.h"
#include <iostream>
#include <algorithm>
#include <opencv2/imgproc.hpp>

namespace model_deploy {

StereoCamera::StereoCamera() = default;

StereoCamera::~StereoCamera() {
    stop();
}

StereoCamera::StereoCamera(StereoCamera&& other) noexcept
    : device_(std::move(other.device_))
    , pipeline_(std::move(other.pipeline_))
    , config_(std::move(other.config_))
    , running_(other.running_)
    , has_left_ir_(other.has_left_ir_)
    , has_right_ir_(other.has_right_ir_)
    , has_color_(other.has_color_)
    , actual_resolution_(other.actual_resolution_)
    , device_info_(std::move(other.device_info_)) {
    other.running_ = false;
}

StereoCamera& StereoCamera::operator=(StereoCamera&& other) noexcept {
    if (this != &other) {
        stop();
        device_ = std::move(other.device_);
        pipeline_ = std::move(other.pipeline_);
        config_ = std::move(other.config_);
        running_ = other.running_;
        has_left_ir_ = other.has_left_ir_;
        has_right_ir_ = other.has_right_ir_;
        has_color_ = other.has_color_;
        actual_resolution_ = other.actual_resolution_;
        device_info_ = std::move(other.device_info_);
        other.running_ = false;
    }
    return *this;
}

std::shared_ptr<ob::StreamProfile> StereoCamera::selectProfile(
    OBSensorType sensorType, int targetW, int targetH, 
    int targetFps, OBFormat targetFormat) {
    
    auto profileList = pipeline_->getStreamProfileList(sensorType);
    if (!profileList || profileList->getCount() == 0) {
        return nullptr;
    }

    std::shared_ptr<ob::StreamProfile> exactMatch;
    std::shared_ptr<ob::StreamProfile> sameFormatMatch;
    std::shared_ptr<ob::StreamProfile> anyMatch;

    for (uint32_t i = 0; i < profileList->getCount(); ++i) {
        auto profile = profileList->getProfile(i);
        if (!profile) continue;

        if (!anyMatch) {
            anyMatch = profile;
        }

        if (profile->getFormat() != targetFormat) {
            continue;
        }

        if (!sameFormatMatch) {
            sameFormatMatch = profile;
        }

        if (!profile->is<ob::VideoStreamProfile>()) {
            continue;
        }

        auto vp = profile->as<ob::VideoStreamProfile>();
        if (static_cast<int>(vp->getWidth()) == targetW &&
            static_cast<int>(vp->getHeight()) == targetH &&
            static_cast<int>(vp->getFps()) == targetFps) {
            exactMatch = profile;
            break;
        }
    }

    if (exactMatch) return exactMatch;
    if (sameFormatMatch) return sameFormatMatch;
    return anyMatch;
}

bool StereoCamera::initialize(int width, int height, int fps) {
    try {
        std::cout << "Initializing stereo camera..." << std::endl;

        ob::Context context;
        // Enable network device discovery (required for Ethernet-connected cameras like Gemini 435Le)
        context.enableNetDeviceEnumeration(true);
        auto deviceList = context.queryDeviceList();
        if (!deviceList || deviceList->getCount() == 0) {
            std::cerr << "[Error] No Orbbec device found" << std::endl;
            return false;
        }

        device_ = deviceList->getDevice(0);
        auto devInfo = device_->getDeviceInfo();
        device_info_ = std::string(devInfo->getName()) + " (SN: " + devInfo->getSerialNumber() + ")";
        
        std::cout << "Device: " << device_info_ << std::endl;
        std::cout << "Firmware: " << devInfo->getFirmwareVersion() << std::endl;

        pipeline_ = std::make_shared<ob::Pipeline>(device_);
        config_ = std::make_shared<ob::Config>();

        // Check available sensors
        auto sensorList = device_->getSensorList();
        for (uint32_t i = 0; i < sensorList->getCount(); i++) {
            auto sensorType = sensorList->getSensorType(i);
            if (sensorType == OB_SENSOR_IR_LEFT) has_left_ir_ = true;
            if (sensorType == OB_SENSOR_IR_RIGHT) has_right_ir_ = true;
            if (sensorType == OB_SENSOR_COLOR) has_color_ = true;
        }

        if (!has_left_ir_ || !has_right_ir_) {
            std::cerr << "[Error] Device does not support stereo IR (left=" 
                      << has_left_ir_ << ", right=" << has_right_ir_ << ")" << std::endl;
            return false;
        }

        // Enable left IR stream
        auto leftProfile = selectProfile(OB_SENSOR_IR_LEFT, width, height, fps, OB_FORMAT_Y8);
        if (!leftProfile) {
            std::cerr << "[Error] Left IR stream profile not found" << std::endl;
            return false;
        }
        config_->enableStream(leftProfile);
        
        // Enable right IR stream
        auto rightProfile = selectProfile(OB_SENSOR_IR_RIGHT, width, height, fps, OB_FORMAT_Y8);
        if (!rightProfile) {
            std::cerr << "[Error] Right IR stream profile not found" << std::endl;
            return false;
        }
        config_->enableStream(rightProfile);

        // Get actual resolution from left profile
        if (leftProfile->is<ob::VideoStreamProfile>()) {
            auto vp = leftProfile->as<ob::VideoStreamProfile>();
            actual_resolution_.width = static_cast<int>(vp->getWidth());
            actual_resolution_.height = static_cast<int>(vp->getHeight());
            fps = static_cast<int>(vp->getFps());
        }

        std::cout << "Stream config: " << actual_resolution_.width << "x" 
                  << actual_resolution_.height << "@" << fps << "fps, Y8" << std::endl;

        // Set frame aggregation to require all frame types (hardware frame completeness)
        config_->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE);

        // Enable hardware frame sync BEFORE starting pipeline
        // For stereo cameras (Gemini 435 etc.), left/right IR sensors share the same
        // hardware clock and are triggered simultaneously. enableFrameSync() ensures
        // the SDK matches frames by their hardware timestamps.
        pipeline_->enableFrameSync();

        // Start pipeline
        pipeline_->start(config_);

        running_ = true;
        std::cout << "Camera initialized successfully!" << std::endl;
        return true;

    } catch (ob::Error& e) {
        std::cerr << "[SDK Error] " << e.getFunction() << ": " << e.what() << std::endl;
        return false;
    } catch (std::exception& e) {
        std::cerr << "[Exception] " << e.what() << std::endl;
        return false;
    }
}

void StereoCamera::warmup(int count) {
    if (!running_) return;
    
    std::cout << "Warming up camera (discarding " << count << " frames)..." << std::endl;
    for (int i = 0; i < count; ++i) {
        auto frameSet = pipeline_->waitForFrameset(5000);
        if (frameSet) {
            std::cout << "  Warm-up frame " << (i + 1) << "/" << count << std::endl;
        }
    }
}

StereoFramePair StereoCamera::captureStereoFrame(int timeout_ms) {
    StereoFramePair result;
    
    if (!running_) {
        std::cerr << "[Error] Camera is not running" << std::endl;
        return result;
    }

    try {
        auto frameSet = pipeline_->waitForFrameset(timeout_ms);
        if (!frameSet) {
            std::cerr << "[Error] Failed to get frame set (timeout)" << std::endl;
            return result;
        }

        // Verify both frames are present
        if (frameSet->getCount() < 2) {
            std::cerr << "[Warning] Frame set only contains " << frameSet->getCount() << " frame(s)" << std::endl;
        }

        // Extract left IR frame
        auto leftFrame = frameSet->getFrame(OB_FRAME_IR_LEFT);
        if (!leftFrame) {
            std::cerr << "[Error] Left IR frame missing" << std::endl;
            return result;
        }

        // Extract right IR frame
        auto rightFrame = frameSet->getFrame(OB_FRAME_IR_RIGHT);
        if (!rightFrame) {
            std::cerr << "[Error] Right IR frame missing" << std::endl;
            return result;
        }

        auto leftVideo = leftFrame->as<ob::VideoFrame>();
        auto rightVideo = rightFrame->as<ob::VideoFrame>();
        
        if (!leftVideo || !rightVideo) {
            std::cerr << "[Error] Failed to cast frames to VideoFrame" << std::endl;
            return result;
        }

        int w = static_cast<int>(leftVideo->getWidth());
        int h = static_cast<int>(leftVideo->getHeight());
        uint64_t left_ts = leftVideo->getTimeStampUs();
        uint64_t right_ts = rightVideo->getTimeStampUs();
        uint64_t ts_diff = (left_ts > right_ts) ? (left_ts - right_ts) : (right_ts - left_ts);

        // Hardware sync validation: frames from the same stereo device share a common
        // hardware clock and are triggered simultaneously. Timestamp diff should be
        // well under 1ms (typically < 100us).
        std::cout << "  Hardware sync: left_ts=" << left_ts
                  << " us, right_ts=" << right_ts
                  << " us, diff=" << ts_diff << " us";

        if (ts_diff > 1000) {
            // > 1ms diff indicates sync failure — reject the pair
            std::cout << " [REJECTED: exceeds 1ms hardware sync threshold]";
            std::cerr << "[Error] Hardware sync failed: timestamp diff " << ts_diff
                      << " us exceeds 1ms threshold. Frames rejected." << std::endl;
            return result;
        }
        std::cout << " [OK]" << std::endl;

        // Create cv::Mat from raw data (deep copy)
        cv::Mat left_gray(h, w, CV_8UC1, reinterpret_cast<void*>(leftVideo->getData()));
        cv::Mat right_gray(h, w, CV_8UC1, reinterpret_cast<void*>(rightVideo->getData()));

        // Convert grayscale Y8 to BGR 3-channel
        // The stereo model expects 3-channel images; grayscale replicated to all channels works fine
        cv::cvtColor(left_gray.clone(), result.left, cv::COLOR_GRAY2BGR);
        cv::cvtColor(right_gray.clone(), result.right, cv::COLOR_GRAY2BGR);

        result.timestamp_us = left_ts;
        result.valid = true;

    } catch (ob::Error& e) {
        std::cerr << "[SDK Error] " << e.getFunction() << ": " << e.what() << std::endl;
    } catch (std::exception& e) {
        std::cerr << "[Exception] " << e.what() << std::endl;
    }

    return result;
}

ff_stereo::CameraIntrinsics StereoCamera::getIntrinsics() {
    ff_stereo::CameraIntrinsics result;
    if (!pipeline_ || !running_) {
        std::cerr << "[Warning] Camera not running, cannot get intrinsics" << std::endl;
        return result;
    }
    try {
        // Method 1: Use calibration param for per-sensor intrinsics + extrinsics
        OBCalibrationParam calib = pipeline_->getCalibrationParam(config_);
        auto& leftIntrin = calib.intrinsics[OB_SENSOR_IR_LEFT];
        auto& left2right = calib.extrinsics[OB_SENSOR_IR_LEFT][OB_SENSOR_IR_RIGHT];

        // Check calibration resolution vs actual stream resolution
        int calib_w = leftIntrin.width;
        int calib_h = leftIntrin.height;
        float scale_x = (calib_w > 0) ? static_cast<float>(actual_resolution_.width) / calib_w : 1.0f;
        float scale_y = (calib_h > 0) ? static_cast<float>(actual_resolution_.height) / calib_h : 1.0f;

        result.fx = leftIntrin.fx * scale_x;
        result.fy = leftIntrin.fy * scale_y;
        result.cx = leftIntrin.cx * scale_x;
        result.cy = leftIntrin.cy * scale_y;
        result.baseline = std::abs(left2right.trans[0]) / 1000.0f;

        std::cout << "Camera intrinsics (from calibration):" << std::endl;
        std::cout << "  Calibration resolution: " << calib_w << "x" << calib_h << std::endl;
        std::cout << "  Stream resolution: " << actual_resolution_.width << "x" << actual_resolution_.height << std::endl;
        if (std::abs(scale_x - 1.0f) > 0.001f || std::abs(scale_y - 1.0f) > 0.001f) {
            std::cout << "  Scaling intrinsics: scale_x=" << scale_x << ", scale_y=" << scale_y << std::endl;
        }
        std::cout << "  fx=" << result.fx << ", fy=" << result.fy;
        std::cout << ", cx=" << result.cx << ", cy=" << result.cy << std::endl;
        std::cout << "  baseline=" << result.baseline << "m (from IR left→right extrinsic)" << std::endl;
    } catch (ob::Error& e) {
        std::cerr << "[Warning] getCalibrationParam failed: " << e.what() << std::endl;
        // Fallback to OBCameraParam
        try {
            OBCameraParam param = pipeline_->getCameraParam();
            result.fx = param.depthIntrinsic.fx;
            result.fy = param.depthIntrinsic.fy;
            result.cx = param.depthIntrinsic.cx;
            result.cy = param.depthIntrinsic.cy;
            result.baseline = param.transform.trans[0] / 1000.0f;
            std::cout << "Camera intrinsics (from camera param, fallback):" << std::endl;
            std::cout << "  WARNING: baseline from D2C transform may be inaccurate for stereo." << std::endl;
            std::cout << "  Consider using --intrinsics <file> for precise point clouds." << std::endl;
            std::cout << "  fx=" << result.fx << ", fy=" << result.fy;
            std::cout << ", cx=" << result.cx << ", cy=" << result.cy << std::endl;
            std::cout << "  baseline=" << result.baseline << "m" << std::endl;
        } catch (...) {
            std::cerr << "[Warning] getCameraParam also failed" << std::endl;
        }
    } catch (std::exception& e) {
        std::cerr << "[Warning] Failed to get camera params: " << e.what() << std::endl;
    }
    return result;
}

bool StereoCamera::getIRtoRGBExtrinsics(float rot[9], float trans[3]) {
    if (!has_color_) {
        std::cout << "Device has no RGB sensor, skipping IR→RGB transform." << std::endl;
        return false;
    }
    if (!pipeline_ || !running_) {
        std::cerr << "[Warning] Camera not running, cannot get IR→RGB extrinsics" << std::endl;
        return false;
    }
    try {
        OBCalibrationParam calib = pipeline_->getCalibrationParam(config_);
        auto& ir2rgb = calib.extrinsics[OB_SENSOR_COLOR][OB_SENSOR_IR_LEFT];
        for (int i = 0; i < 9; ++i) rot[i] = ir2rgb.rot[i];
        trans[0] = ir2rgb.trans[0] / 1000.0f;  // mm → m
        trans[1] = ir2rgb.trans[1] / 1000.0f;
        trans[2] = ir2rgb.trans[2] / 1000.0f;
        std::cout << "IR→RGB extrinsics:" << std::endl;
        std::cout << "  R: [" << rot[0] << ", " << rot[1] << ", " << rot[2] << "]" << std::endl;
        std::cout << "     [" << rot[3] << ", " << rot[4] << ", " << rot[5] << "]" << std::endl;
        std::cout << "     [" << rot[6] << ", " << rot[7] << ", " << rot[8] << "]" << std::endl;
        std::cout << "  T: [" << trans[0] << ", " << trans[1] << ", " << trans[2] << "] m" << std::endl;
        return true;
    } catch (ob::Error& e) {
        std::cerr << "[Warning] Failed to get IR→RGB extrinsics: " << e.what() << std::endl;
        return false;
    }
}

void StereoCamera::stop() {
    if (pipeline_ && running_) {
        try {
            pipeline_->disableFrameSync();
        } catch (...) {}
        try {
            pipeline_->stop();
        } catch (...) {
            // Ignore errors during stop
        }
    }
    running_ = false;
    pipeline_.reset();
    device_.reset();
    config_.reset();
}

} // namespace model_deploy
