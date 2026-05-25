// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file example_multidevice.cpp
 * @brief OrbbecAllInOne 多设备示例
 * 
 * 演示多设备同时使用：
 * 1. 打开多个设备
 * 2. 同步捕获多个设备的帧
 * 3. 设备间时间同步
 */

#include <OrbbecAllInOne/OrbbecCameraManager.h>
#include <OrbbecAllInOne/OrbbecCamera.h>
#include <iostream>
#include <vector>
#include <thread>
#include <atomic>
#include <chrono>

using namespace ob_allinone;

int main(int argc, char** argv) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "  OrbbecAllInOne - Multi-Device Example" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // 创建设备管理器
        OrbbecCameraManager manager;
        
        // 检查设备数量
        uint32_t deviceCount = manager.getDeviceCount();
        std::cout << "Found " << deviceCount << " device(s)" << std::endl;
        
        if(deviceCount == 0) {
            std::cout << "No devices found. Please connect at least one camera." << std::endl;
            return 0;
        }
        
        // 打开所有设备
        std::cout << std::endl;
        std::cout << "Opening all devices..." << std::endl;
        auto cameras = manager.openAllDevices();
        
        if(cameras.empty()) {
            std::cerr << "Failed to open any device!" << std::endl;
            return -1;
        }
        
        std::cout << "Successfully opened " << cameras.size() << " device(s)" << std::endl;
        
        // 配置每个相机
        std::cout << std::endl;
        std::cout << "Configuring cameras..." << std::endl;
        
        for(size_t i = 0; i < cameras.size(); i++) {
            auto& camera = cameras[i];
            
            // 使用较低分辨率以支持多设备
            camera->enableDepthStream(640, 480, 30);
            
            // 只在第一个设备上启用彩色流（演示用途）
            if(i == 0) {
                camera->enableColorStream(640, 480, 30);
                std::cout << "  Camera [" << i << "]: Depth 640x480@30fps + Color 640x480@30fps" << std::endl;
            }
            else {
                std::cout << "  Camera [" << i << "]: Depth 640x480@30fps" << std::endl;
            }
        }
        
        // 启动所有相机
        std::cout << std::endl;
        std::cout << "Starting all cameras..." << std::endl;
        
        for(size_t i = 0; i < cameras.size(); i++) {
            cameras[i]->start();
            std::cout << "  Camera [" << i << "] started" << std::endl;
        }
        
        std::cout << std::endl;
        std::cout << "Capturing frames from all cameras (5 seconds)..." << std::endl;
        std::cout << std::endl;
        
        // 捕获帧
        std::atomic<uint64_t> totalFrames{0};
        std::atomic<bool> running{true};
        
        auto startTime = std::chrono::high_resolution_clock::now();
        int frameCounter = 0;
        
        while(running) {
            bool allValid = true;
            
            std::cout << "Frame " << frameCounter << ": ";
            
            for(size_t i = 0; i < cameras.size(); i++) {
                auto frameSet = cameras[i]->waitForFrames(100);
                
                if(frameSet) {
                    auto depthFrame = frameSet->getDepthFrame();
                    if(depthFrame) {
                        uint32_t w = depthFrame->getWidth();
                        uint32_t h = depthFrame->getHeight();
                        float centerDepth = depthFrame->getDepthAt(w/2, h/2);
                        
                        std::cout << "Cam[" << i << "] ";
                        std::cout << "D=" << centerDepth << "mm ";
                        std::cout << "ts=" << depthFrame->getTimestampUs();
                    }
                    else {
                        allValid = false;
                    }
                    
                    if(i < cameras.size() - 1) {
                        std::cout << " | ";
                    }
                    
                    totalFrames++;
                }
                else {
                    std::cout << "Cam[" << i << "] TIMEOUT | ";
                    allValid = false;
                }
            }
            
            std::cout << std::endl;
            frameCounter++;
            
            // 检查时间
            auto now = std::chrono::high_resolution_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - startTime);
            if(elapsed.count() >= 5) {
                running = false;
            }
            
            // 小延迟
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        
        std::cout << std::endl;
        std::cout << "Total frames captured: " << totalFrames.load() << std::endl;
        std::cout << "Average FPS per camera: " << (frameCounter / 5.0) << std::endl;
        
        // 停止所有相机
        std::cout << std::endl;
        std::cout << "Stopping all cameras..." << std::endl;
        
        for(size_t i = 0; i < cameras.size(); i++) {
            cameras[i]->stop();
            std::cout << "  Camera [" << i << "] stopped" << std::endl;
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
