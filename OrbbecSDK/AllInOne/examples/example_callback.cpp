// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file example_callback.cpp
 * @brief OrbbecAllInOne 回调方式使用示例
 * 
 * 演示使用回调方式接收帧数据：
 * 1. 设置帧回调
 * 2. 启动流
 * 3. 在回调中处理帧
 */

#include <OrbbecAllInOne/OrbbecCamera.h>
#include <OrbbecAllInOne/OrbbecCameraManager.h>
#include <iostream>
#include <mutex>
#include <atomic>
#include <chrono>
#include <thread>

using namespace ob_allinone;

int main(int argc, char** argv) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "  OrbbecAllInOne - Callback Example" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // 创建相机
        std::cout << "Initializing camera..." << std::endl;
        OrbbecCamera camera;
        
        if(!camera.isInitialized()) {
            std::cerr << "Failed to initialize camera!" << std::endl;
            return -1;
        }
        
        // 配置流
        std::cout << "Configuring streams..." << std::endl;
        camera.enableDepthStream(640, 480, 30);
        camera.enableColorStream(640, 480, 30);
        std::cout << "  - Depth: 640x480@30fps" << std::endl;
        std::cout << "  - Color: 640x480@30fps" << std::endl;
        std::cout << std::endl;
        
        // 共享数据
        std::mutex frameMutex;
        FrameSetPtr latestFrameSet;
        std::atomic<uint64_t> frameCount{0};
        std::atomic<bool> running{true};
        
        // 设置回调
        std::cout << "Setting up callbacks..." << std::endl;
        
        // 方式 1: 帧集合回调
        camera.setFramesetCallback([&](FrameSetPtr frameSet) {
            std::lock_guard<std::mutex> lock(frameMutex);
            latestFrameSet = frameSet;
            frameCount++;
        });
        
        // 方式 2: 单独帧回调（可选）
        camera.setDepthFrameCallback([&](DepthFramePtr frame) {
            // 可以在这里处理深度帧
            (void)frame; // 示例中不使用
        });
        
        // 使用回调方式启动
        std::cout << "Starting camera with callbacks..." << std::endl;
        camera.start();
        std::cout << "Camera started. Capturing for 10 seconds..." << std::endl;
        std::cout << std::endl;
        
        // 主循环：处理回调接收到的帧
        auto startTime = std::chrono::high_resolution_clock::now();
        int displayCount = 0;
        
        while(running) {
            FrameSetPtr frameSet;
            
            // 获取最新帧
            {
                std::lock_guard<std::mutex> lock(frameMutex);
                frameSet = latestFrameSet;
            }
            
            if(frameSet) {
                auto depthFrame = frameSet->getDepthFrame();
                auto colorFrame = frameSet->getColorFrame();
                
                // 简单处理：每30帧显示一次信息
                if(displayCount % 30 == 0) {
                    std::cout << "Processed frame " << frameCount.load();
                    
                    if(depthFrame) {
                        uint32_t w = depthFrame->getWidth();
                        uint32_t h = depthFrame->getHeight();
                        float centerDepth = depthFrame->getDepthAt(w/2, h/2);
                        std::cout << " | Depth [" << w << "x" << h << "] center=" 
                                  << centerDepth << "mm";
                    }
                    
                    if(colorFrame) {
                        std::cout << " | Color [" << colorFrame->getWidth() 
                                  << "x" << colorFrame->getHeight() << "]";
                    }
                    
                    std::cout << std::endl;
                }
                
                displayCount++;
            }
            
            // 检查是否超时
            auto now = std::chrono::high_resolution_clock::now();
            auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(now - startTime);
            if(elapsed.count() >= 10) {
                running = false;
            }
            
            // 小延迟避免CPU占用过高
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
        }
        
        std::cout << std::endl;
        std::cout << "Total frames received: " << frameCount.load() << std::endl;
        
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
