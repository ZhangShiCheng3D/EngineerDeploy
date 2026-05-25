// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file example_advanced.cpp
 * @brief OrbbecAllInOne 高级配置示例
 * 
 * 演示高级功能：
 * 1. 快速配置模式
 * 2. 设备属性设置
 * 3. IMU 数据捕获
 * 4. 帧同步设置
 */

#include <OrbbecAllInOne/OrbbecCamera.h>
#include <OrbbecAllInOne/OrbbecCameraManager.h>
#include <iostream>
#include <thread>
#include <chrono>

using namespace ob_allinone;

int main(int argc, char** argv) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "  OrbbecAllInOne - Advanced Example" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // 创建设备管理器
        OrbbecCameraManager manager;
        
        // 设置日志级别
        OrbbecCameraManager::setLogToConsole(OB_LOG_SEVERITY_INFO);
        
        // 打开第一个设备
        std::cout << "Opening first device..." << std::endl;
        auto camera = manager.openFirstDevice();
        if(!camera) {
            std::cerr << "Failed to open device!" << std::endl;
            return -1;
        }
        
        // 检查设备支持的功能
        auto device = camera->getDevice();
        bool hasColor = device->hasSensor(OB_SENSOR_COLOR);
        bool hasDepth = device->hasSensor(OB_SENSOR_DEPTH);
        bool hasIR = device->hasSensor(OB_SENSOR_IR);
        bool hasAccel = device->hasSensor(OB_SENSOR_ACCEL);
        bool hasGyro = device->hasSensor(OB_SENSOR_GYRO);
        
        std::cout << std::endl;
        std::cout << "Device capabilities:" << std::endl;
        std::cout << "  - Color: " << (hasColor ? "Yes" : "No") << std::endl;
        std::cout << "  - Depth: " << (hasDepth ? "Yes" : "No") << std::endl;
        std::cout << "  - IR: " << (hasIR ? "Yes" : "No") << std::endl;
        std::cout << "  - Accel: " << (hasAccel ? "Yes" : "No") << std::endl;
        std::cout << "  - Gyro: " << (hasGyro ? "Yes" : "No") << std::endl;
        
        // 使用快速配置
        std::cout << std::endl;
        std::cout << "Using quick setup for RGBD mode..." << std::endl;
        camera->setupForRGBD();
        
        // 如果支持IMU，启用IMU流
        if(hasAccel || hasGyro) {
            std::cout << "Enabling IMU streams..." << std::endl;
            if(hasAccel) {
                camera->enableAccelStream(OB_ACCEL_FULL_SCALE_RANGE_4G, OB_ACCEL_SAMPLE_RATE_200_HZ);
                std::cout << "  - Accel: 4G, 200Hz" << std::endl;
            }
            if(hasGyro) {
                camera->enableGyroStream(OB_GYRO_FULL_SCALE_RANGE_1000DPS, OB_GYRO_SAMPLE_RATE_200_HZ);
                std::cout << "  - Gyro: 1000DPS, 200Hz" << std::endl;
            }
        }
        
        // 配置帧同步
        std::cout << std::endl;
        std::cout << "Configuring frame synchronization..." << std::endl;
        camera->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_ANY_SITUATION);
        std::cout << "  - Aggregate output mode: ANY_SITUATION" << std::endl;
        
        // 设备属性设置
        std::cout << std::endl;
        std::cout << "Configuring device properties..." << std::endl;
        
        // 激光功率
        if(device->isPropertySupported(OB_PROP_LASER_POWER_INT)) {
            auto range = device->getIntPropertyRange(OB_PROP_LASER_POWER_INT);
            int currentPower = device->getLaserPower();
            std::cout << "  - Laser power: " << currentPower 
                      << " (range: " << range.min << "-" << range.max << ")" << std::endl;
            
            // 设置为最大值的 80%
            int newPower = static_cast<int>(range.max * 0.8);
            device->setLaserPower(newPower);
            std::cout << "    Set to: " << newPower << std::endl;
        }
        
        // 自动曝光
        if(device->isPropertySupported(OB_PROP_COLOR_AUTO_EXPOSURE_BOOL)) {
            bool autoExp = device->getAutoExposure();
            std::cout << "  - Auto exposure: " << (autoExp ? "On" : "Off") << std::endl;
        }
        
        // 自动白平衡
        if(device->isPropertySupported(OB_PROP_COLOR_AUTO_WHITE_BALANCE_BOOL)) {
            bool autoWB = device->getAutoWhiteBalance();
            std::cout << "  - Auto white balance: " << (autoWB ? "On" : "Off") << std::endl;
        }
        
        // 全局时间戳
        if(device->isGlobalTimestampSupported()) {
            std::cout << "  - Global timestamp supported" << std::endl;
            device->enableGlobalTimestamp(true);
            std::cout << "    Enabled global timestamp" << std::endl;
        }
        
        // 启动相机
        std::cout << std::endl;
        std::cout << "Starting camera..." << std::endl;
        camera->start();
        
        // 启用帧同步（流启动后才能启用）
        camera->enableFrameSync();
        std::cout << "  - Frame sync enabled" << std::endl;
        
        // 捕获帧
        std::cout << std::endl;
        std::cout << "Capturing frames for 5 seconds..." << std::endl;
        std::cout << std::endl;
        
        int frameCount = 0;
        auto startTime = std::chrono::high_resolution_clock::now();
        
        while(true) {
            auto frameSet = camera->waitForFrames(1000);
            if(!frameSet) {
                std::cerr << "Timeout waiting for frames!" << std::endl;
                continue;
            }
            
            std::cout << "Frame " << frameCount << ": ";
            
            // 深度帧
            auto depthFrame = frameSet->getDepthFrame();
            if(depthFrame) {
                float centerDepth = depthFrame->getDepthAt(
                    depthFrame->getWidth() / 2, 
                    depthFrame->getHeight() / 2);
                std::cout << "Depth center=" << centerDepth << "mm ";
            }
            
            // 彩色帧
            auto colorFrame = frameSet->getColorFrame();
            if(colorFrame) {
                std::cout << "Color OK ";
            }
            
            // IMU 数据
            IMUData imuData;
            if(frameSet->getIMUData(imuData)) {
                std::cout << "IMU ";
                std::cout << "A(" << std::fixed << std::setprecision(2)
                          << imuData.accelX << ", "
                          << imuData.accelY << ", "
                          << imuData.accelZ << ") ";
                std::cout << "G(" << imuData.gyroX << ", "
                          << imuData.gyroY << ", "
                          << imuData.gyroZ << ") ";
                std::cout << "T=" << imuData.temperature << "C";
            }
            
            std::cout << std::endl;
            
            frameCount++;
            
            // 检查时间
            auto now = std::chrono::high_resolution_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - startTime);
            if(elapsed.count() >= 5) {
                break;
            }
            
            // 控制帧率显示
            if(frameCount % 30 == 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(100));
            }
        }
        
        std::cout << std::endl;
        std::cout << "Captured " << frameCount << " frames" << std::endl;
        
        // 停止相机
        std::cout << std::endl;
        std::cout << "Stopping camera..." << std::endl;
        camera->stop();
        
        std::cout << std::endl;
        std::cout << "Example completed successfully!" << std::endl;
        
        return 0;
    }
    catch(const OrbbecException& e) {
        std::cerr << "OrbbecException: " << e.what() << std::endl;
        std::cerr << "  Function: " << e.getFunction() << std::endl;
        return -1;
    }
    catch(const std::exception& e) {
        std::cerr << "Exception: " << e.what() << std::endl;
        return -1;
    }
    
    return 0;
}
