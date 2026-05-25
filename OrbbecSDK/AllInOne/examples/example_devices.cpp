// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file example_devices.cpp
 * @brief OrbbecAllInOne 设备管理示例
 * 
 * 演示设备枚举和管理功能：
 * 1. 列出所有设备
 * 2. 获取设备信息
 * 3. 通过不同方式打开设备
 */

#include <OrbbecAllInOne/OrbbecCameraManager.h>
#include <OrbbecAllInOne/OrbbecCamera.h>
#include <iostream>

using namespace ob_allinone;

int main(int argc, char** argv) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "  OrbbecAllInOne - Device Management" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // 打印 SDK 版本
        std::cout << "SDK Version: " << OrbbecCameraManager::getSdkVersion() << std::endl;
        std::cout << std::endl;

        // 创建设备管理器
        OrbbecCameraManager manager;
        
        // 列出所有设备
        std::cout << "Listing all devices..." << std::endl;
        manager.printDeviceList();
        std::cout << std::endl;
        
        // 获取设备数量
        uint32_t deviceCount = manager.getDeviceCount();
        std::cout << "Device count: " << deviceCount << std::endl;
        
        if(deviceCount == 0) {
            std::cout << "No devices found. Please connect a camera and try again." << std::endl;
            return 0;
        }
        
        // 获取设备信息列表
        auto devices = manager.listDevices();
        
        for(size_t i = 0; i < devices.size(); i++) {
            const auto& info = devices[i];
            std::cout << std::endl;
            std::cout << "Device [" << i << "] Details:" << std::endl;
            std::cout << "  Name: " << info.name << std::endl;
            std::cout << "  Serial Number: " << info.serialNumber << std::endl;
            std::cout << "  Firmware: " << info.firmwareVersion << std::endl;
            std::cout << "  Connection: " << info.connectionType << std::endl;
            std::cout << "  IP Address: " << info.ipAddress << std::endl;
            std::cout << "  PID/VID: " << info.pid << "/" << info.vid << std::endl;
            std::cout << "  UID: " << info.uid << std::endl;
        }
        
        // 打开第一个设备
        std::cout << std::endl;
        std::cout << "Opening first device..." << std::endl;
        
        auto camera = manager.openFirstDevice();
        if(!camera) {
            std::cerr << "Failed to open device!" << std::endl;
            return -1;
        }
        
        // 打印设备支持的功能
        auto device = camera->getDevice();
        if(device) {
            std::cout << std::endl;
            std::cout << "Device Capabilities:" << std::endl;
            
            // 支持的传感器
            auto sensors = device->getSupportedSensors();
            std::cout << "  Supported Sensors:" << std::endl;
            for(auto sensor : sensors) {
                const char* name = "";
                switch(sensor) {
                    case OB_SENSOR_DEPTH: name = "Depth"; break;
                    case OB_SENSOR_COLOR: name = "Color"; break;
                    case OB_SENSOR_IR: name = "IR"; break;
                    case OB_SENSOR_IR_LEFT: name = "IR Left"; break;
                    case OB_SENSOR_IR_RIGHT: name = "IR Right"; break;
                    case OB_SENSOR_ACCEL: name = "Accel"; break;
                    case OB_SENSOR_GYRO: name = "Gyro"; break;
                    default: name = "Unknown"; break;
                }
                std::cout << "    - " << name << std::endl;
            }
            
            // 深度流配置
            if(device->hasSensor(OB_SENSOR_DEPTH)) {
                std::cout << std::endl;
                std::cout << "  Depth Stream Profiles:" << std::endl;
                auto profiles = device->getDepthStreamProfiles();
                for(const auto& profile : profiles) {
                    std::cout << "    - " << profile.toString() << std::endl;
                }
            }
            
            // 彩色流配置
            if(device->hasSensor(OB_SENSOR_COLOR)) {
                std::cout << std::endl;
                std::cout << "  Color Stream Profiles:" << std::endl;
                auto profiles = device->getColorStreamProfiles();
                for(const auto& profile : profiles) {
                    std::cout << "    - " << profile.toString() << std::endl;
                }
            }
            
            // 深度工作模式
            auto modes = device->getDepthWorkModeList();
            if(!modes.empty()) {
                std::cout << std::endl;
                std::cout << "  Depth Work Modes:" << std::endl;
                for(const auto& mode : modes) {
                    std::cout << "    - " << mode;
                    if(mode == device->getCurrentDepthWorkMode()) {
                        std::cout << " (current)";
                    }
                    std::cout << std::endl;
                }
            }
            
            // 预设
            auto presets = device->getAvailablePresets();
            if(!presets.empty()) {
                std::cout << std::endl;
                std::cout << "  Available Presets:" << std::endl;
                for(const auto& preset : presets) {
                    std::cout << "    - " << preset;
                    if(preset == device->getCurrentPreset()) {
                        std::cout << " (current)";
                    }
                    std::cout << std::endl;
                }
            }
            
            // 检查属性支持
            std::cout << std::endl;
            std::cout << "  Property Support:" << std::endl;
            std::cout << "    - Laser Power: " 
                      << (device->isPropertySupported(OB_PROP_LASER_POWER_INT) ? "Yes" : "No")
                      << std::endl;
            std::cout << "    - Auto Exposure: "
                      << (device->isPropertySupported(OB_PROP_COLOR_AUTO_EXPOSURE_BOOL) ? "Yes" : "No")
                      << std::endl;
            std::cout << "    - Global Timestamp: "
                      << (device->isGlobalTimestampSupported() ? "Yes" : "No")
                      << std::endl;
        }
        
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
