// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file example_single_header.cpp
 * @brief Single header usage example
 * 
 * This example demonstrates using only OrbbecAllInOne.h
 */

#include <OrbbecAllInOne.h>
#include <iostream>
#include <thread>
#include <chrono>

USE_OB_ALLINONE

int main(int argc, char** argv) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "  Single Header Usage Example" << std::endl;
        std::cout << "  Version: " << obGetVersion() << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // Method 1: Global helper functions
        std::cout << "--- Method 1: Global Helper Functions ---" << std::endl;
        
        obPrintDevices();
        
        if(!obHasDevice()) {
            std::cout << "No device connected!" << std::endl;
            return 0;
        }
        
        // Method 2: Static factory methods
        std::cout << "--- Method 2: Static Factory Methods ---" << std::endl;
        
        auto cam1 = Camera::create();
        if(cam1) {
            std::cout << "Camera created successfully" << std::endl;
        }
        
        auto cam2 = Camera::createRGBD();
        if(cam2) {
            std::cout << "RGBD Camera created and configured" << std::endl;
        }
        
        // Method 3: Global quick functions
        std::cout << std::endl;
        std::cout << "--- Method 3: Global Quick Functions ---" << std::endl;
        
        auto camera = obOpenCamera();
        if(!camera) {
            std::cerr << "Failed to open camera!" << std::endl;
            return -1;
        }
        
        // Configuration & Streaming
        std::cout << std::endl;
        std::cout << "--- Configuration & Streaming ---" << std::endl;
        
        auto device = camera->getDevice();
        if(device) {
            std::cout << "Device: " << device->getInfo().name << std::endl;
            std::cout << "Serial: " << device->getInfo().serialNumber << std::endl;
        }
        
        camera->setupForRGBD();
        std::cout << "Configured for RGBD mode" << std::endl;
        
        camera->start();
        std::cout << "Camera started" << std::endl;
        
        // Frame Capture
        std::cout << std::endl;
        std::cout << "--- Frame Capture ---" << std::endl;
        
        int frameCount = 0;
        auto startTime = std::chrono::high_resolution_clock::now();
        
        while(frameCount < 50) {
            auto frameSet = camera->waitForFrames(1000);
            
            if(!frameSet) {
                std::cerr << "Timeout!" << std::endl;
                continue;
            }
            
            auto depthFrame = frameSet->getDepthFrame();
            auto colorFrame = frameSet->getColorFrame();
            
            if(frameCount % 10 == 0) {
                std::cout << "Frame " << frameCount << ": ";
                
                if(depthFrame) {
                    uint32_t w = depthFrame->getWidth();
                    uint32_t h = depthFrame->getHeight();
                    float centerDepth = depthFrame->getDepthAt(w/2, h/2);
                    std::cout << "Depth[" << w << "x" << h << "] center=" << centerDepth << "mm ";
                }
                
                if(colorFrame) {
                    std::cout << "Color[" << colorFrame->getWidth() << "x" 
                              << colorFrame->getHeight() << "]";
                }
                
                std::cout << std::endl;
            }
            
            frameCount++;
        }
        
        auto endTime = std::chrono::high_resolution_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);
        float fps = static_cast<float>(frameCount) / (duration.count() / 1000.0f);
        
        std::cout << std::endl;
        std::cout << "Captured " << frameCount << " frames in " << duration.count() 
                  << "ms (" << fps << " fps)" << std::endl;
        
        // Cleanup
        std::cout << std::endl;
        std::cout << "--- Cleanup ---" << std::endl;
        
        camera->stop();
        std::cout << "Camera stopped" << std::endl;
        
        std::cout << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << "  Example completed successfully!" << std::endl;
        std::cout << "========================================" << std::endl;
        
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
}
