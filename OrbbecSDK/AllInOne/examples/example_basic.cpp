// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file example_basic.cpp
 * @brief OrbbecAllInOne 基础使用示例
 * 
 * 演示最简单的相机使用方式：
 * 1. 创建相机对象
 * 2. 配置流
 * 3. 启动流
 * 4. 捕获帧
 * 5. 停止流
 */

#include <OrbbecAllInOne/OrbbecCamera.h>
#include <OrbbecAllInOne/OrbbecCameraManager.h>
#include <iostream>
#include <chrono>
#include <thread>

using namespace ob_allinone;

int main(int argc, char** argv) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "  OrbbecAllInOne - Basic Example" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // 方法 1: 使用 OrbbecCameraManager 打开设备
        // OrbbecCameraManager manager;
        // auto camera = manager.openFirstDevice();
        
        // 方法 2: 直接使用 OrbbecCamera（自动打开第一个设备）
        std::cout << "Initializing camera..." << std::endl;
        OrbbecCamera camera;
        
        if(!camera.isInitialized()) {
            std::cerr << "Failed to initialize camera!" << std::endl;
            return -1;
        }
        
        // 打印设备信息
        auto device = camera.getDevice();
        if(device) {
            std::cout << "Device Info:" << std::endl;
            std::cout << device->getInfo().toString() << std::endl;
            std::cout << std::endl;
        }
        
        // 配置流
        std::cout << "Configuring streams..." << std::endl;
        
        // 启用深度流 (640x480@30fps)
        camera.enableDepthStream(640, 480, 30);
        std::cout << "  - Depth: 640x480@30fps" << std::endl;
        
        // 启用彩色流 (1280x720@30fps)
        camera.enableColorStream(1280, 720, 30);
        std::cout << "  - Color: 1280x720@30fps" << std::endl;
        
        // 设置对齐模式（深度对齐到彩色）
        camera.setAlignMode(AlignMode::D2C);
        std::cout << "  - Align mode: D2C" << std::endl;
        
        // 启动相机
        std::cout << "Starting camera..." << std::endl;
        camera.start();
        std::cout << "Camera started successfully!" << std::endl;
        std::cout << std::endl;
        
        // 获取相机参数
        auto params = camera.getCameraParameters();
        std::cout << "Camera Parameters:" << std::endl;
        std::cout << "  Depth: fx=" << params.depthFx() 
                  << ", fy=" << params.depthFy()
                  << ", cx=" << params.depthCx() 
                  << ", cy=" << params.depthCy() << std::endl;
        std::cout << "  Color: fx=" << params.colorFx()
                  << ", fy=" << params.colorFy()
                  << ", cx=" << params.colorCx()
                  << ", cy=" << params.colorCy() << std::endl;
        std::cout << std::endl;
        
        // 捕获帧
        std::cout << "Capturing frames (press Ctrl+C to stop)..." << std::endl;
        std::cout << std::endl;
        
        const int numFrames = 100;
        int frameCount = 0;
        auto startTime = std::chrono::high_resolution_clock::now();
        
        while(frameCount < numFrames) {
            // 等待帧集合，超时 1000ms
            auto frameSet = camera.waitForFrames(1000);
            
            if(!frameSet) {
                std::cerr << "Timeout waiting for frames!" << std::endl;
                continue;
            }
            
            // 获取深度帧
            auto depthFrame = frameSet->getDepthFrame();
            if(depthFrame) {
                uint32_t width = depthFrame->getWidth();
                uint32_t height = depthFrame->getHeight();
                uint64_t timestamp = depthFrame->getTimestampUs();
                
                // 获取中心点的深度值
                float centerDepth = depthFrame->getDepthAt(width / 2, height / 2);
                
                std::cout << "Frame " << frameCount << ": "
                          << "Depth [" << width << "x" << height << "] "
                          << "timestamp=" << timestamp << "us "
                          << "center_depth=" << centerDepth << "mm";
            }
            
            // 获取彩色帧
            auto colorFrame = frameSet->getColorFrame();
            if(colorFrame) {
                std::cout << " | Color [" << colorFrame->getWidth() 
                          << "x" << colorFrame->getHeight() << "]";
            }
            
            std::cout << std::endl;
            
            frameCount++;
            
            // 模拟处理时间（30fps）
            std::this_thread::sleep_for(std::chrono::milliseconds(33));
        }
        
        auto endTime = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
        float fps = static_cast<float>(frameCount) / (duration.count() / 1000.0f);
        
        std::cout << std::endl;
        std::cout << "Captured " << frameCount << " frames in " 
                  << duration.count() << "ms (" << fps << " fps)" << std::endl;
        
        // 停止相机
        std::cout << std::endl;
        std::cout << "Stopping camera..." << std::endl;
        camera.stop();
        std::cout << "Camera stopped." << std::endl;
        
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
