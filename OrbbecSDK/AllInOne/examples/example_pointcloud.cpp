// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file example_pointcloud.cpp
 * @brief OrbbecAllInOne 点云生成示例
 * 
 * 演示点云生成功能：
 * 1. 捕获对齐的 RGBD 帧
 * 2. 生成点云
 * 3. 访问点云数据
 */

#include <OrbbecAllInOne/OrbbecCamera.h>
#include <OrbbecAllInOne/OrbbecCameraManager.h>
#include <iostream>
#include <fstream>
#include <iomanip>

using namespace ob_allinone;

// 保存点云到 PLY 文件
bool savePointCloudToPLY(const std::string& filename, FramePtr pointCloud) {
    if(!pointCloud || !pointCloud->isValid()) {
        std::cerr << "Invalid point cloud frame!" << std::endl;
        return false;
    }
    
    OBFormat format = pointCloud->getFormat();
    const uint8_t* data = pointCloud->getData();
    uint32_t dataSize = pointCloud->getDataSize();
    
    if(!data || dataSize == 0) {
        std::cerr << "Empty point cloud data!" << std::endl;
        return false;
    }
    
    std::ofstream file(filename);
    if(!file.is_open()) {
        std::cerr << "Failed to open file: " << filename << std::endl;
        return false;
    }
    
    // 计算点数
    uint32_t pointCount = 0;
    if(format == OB_FORMAT_POINT) {
        pointCount = dataSize / sizeof(OBPoint);
    }
    else if(format == OB_FORMAT_RGB_POINT) {
        pointCount = dataSize / sizeof(OBColorPoint);
    }
    else {
        std::cerr << "Unsupported point cloud format!" << std::endl;
        return false;
    }
    
    std::cout << "Saving " << pointCount << " points to " << filename << std::endl;
    
    // 写入 PLY 头
    file << "ply" << std::endl;
    file << "format ascii 1.0" << std::endl;
    file << "element vertex " << pointCount << std::endl;
    file << "property float x" << std::endl;
    file << "property float y" << std::endl;
    file << "property float z" << std::endl;
    if(format == OB_FORMAT_RGB_POINT) {
        file << "property uchar red" << std::endl;
        file << "property uchar green" << std::endl;
        file << "property uchar blue" << std::endl;
    }
    file << "end_header" << std::endl;
    
    // 写入点数据
    file << std::fixed << std::setprecision(6);
    
    if(format == OB_FORMAT_POINT) {
        const OBPoint* points = reinterpret_cast<const OBPoint*>(data);
        for(uint32_t i = 0; i < pointCount; i++) {
            if(points[i].z > 0) { // 过滤无效点
                file << points[i].x << " " << points[i].y << " " << points[i].z << std::endl;
            }
        }
    }
    else if(format == OB_FORMAT_RGB_POINT) {
        const OBColorPoint* points = reinterpret_cast<const OBColorPoint*>(data);
        for(uint32_t i = 0; i < pointCount; i++) {
            if(points[i].z > 0) { // 过滤无效点
                file << points[i].x << " " << points[i].y << " " << points[i].z << " "
                     << (int)points[i].r << " " << (int)points[i].g << " " << (int)points[i].b
                     << std::endl;
            }
        }
    }
    
    file.close();
    std::cout << "Point cloud saved successfully!" << std::endl;
    
    return true;
}

int main(int argc, char** argv) {
    try {
        std::cout << "========================================" << std::endl;
        std::cout << "  OrbbecAllInOne - Point Cloud Example" << std::endl;
        std::cout << "========================================" << std::endl;
        std::cout << std::endl;

        // 创建相机
        std::cout << "Initializing camera..." << std::endl;
        OrbbecCamera camera;
        
        if(!camera.isInitialized()) {
            std::cerr << "Failed to initialize camera!" << std::endl;
            return -1;
        }
        
        // 配置 RGBD 流
        std::cout << "Configuring RGBD streams..." << std::endl;
        camera.enableDepthStream(640, 480, 30);
        camera.enableColorStream(640, 480, 30);
        camera.setAlignMode(AlignMode::D2C);
        
        std::cout << "  - Depth: 640x480@30fps" << std::endl;
        std::cout << "  - Color: 640x480@30fps" << std::endl;
        std::cout << "  - Align: D2C" << std::endl;
        std::cout << std::endl;
        
        // 启动相机
        std::cout << "Starting camera..." << std::endl;
        camera.start();
        
        // 预热几帧
        std::cout << "Warming up..." << std::endl;
        for(int i = 0; i < 10; i++) {
            camera.waitForFrames();
        }
        
        // 捕获一帧
        std::cout << "Capturing frame..." << std::endl;
        auto frameSet = camera.waitForFrames();
        if(!frameSet) {
            std::cerr << "Failed to capture frame!" << std::endl;
            camera.stop();
            return -1;
        }
        
        auto depthFrame = frameSet->getDepthFrame();
        auto colorFrame = frameSet->getColorFrame();
        
        if(!depthFrame) {
            std::cerr << "No depth frame!" << std::endl;
            camera.stop();
            return -1;
        }
        
        // 生成点云
        std::cout << std::endl;
        std::cout << "Generating point cloud..." << std::endl;
        
        FramePtr pointCloud;
        if(colorFrame) {
            std::cout << "  - Generating RGB point cloud" << std::endl;
            pointCloud = camera.generatePointCloud(depthFrame, colorFrame);
        }
        else {
            std::cout << "  - Generating depth-only point cloud" << std::endl;
            pointCloud = camera.generatePointCloud(depthFrame);
        }
        
        if(!pointCloud || !pointCloud->isValid()) {
            std::cerr << "Failed to generate point cloud!" << std::endl;
            camera.stop();
            return -1;
        }
        
        // 打印点云信息
        std::cout << std::endl;
        std::cout << "Point Cloud Info:" << std::endl;
        std::cout << "  Format: " << formatToString(pointCloud->getFormat()) << std::endl;
        std::cout << "  Data size: " << pointCloud->getDataSize() << " bytes" << std::endl;
        
        // 计算点数
        uint32_t pointCount = 0;
        if(pointCloud->getFormat() == OB_FORMAT_POINT) {
            pointCount = pointCloud->getDataSize() / sizeof(OBPoint);
        }
        else if(pointCloud->getFormat() == OB_FORMAT_RGB_POINT) {
            pointCount = pointCloud->getDataSize() / sizeof(OBColorPoint);
        }
        std::cout << "  Point count: " << pointCount << std::endl;
        
        // 访问点云数据
        std::cout << std::endl;
        std::cout << "First 10 points:" << std::endl;
        
        if(pointCloud->getFormat() == OB_FORMAT_POINT) {
            const OBPoint* points = reinterpret_cast<const OBPoint*>(pointCloud->getData());
            for(uint32_t i = 0; i < std::min(10u, pointCount); i++) {
                std::cout << "  [" << i << "] (" << points[i].x << ", " 
                          << points[i].y << ", " << points[i].z << ")" << std::endl;
            }
        }
        else if(pointCloud->getFormat() == OB_FORMAT_RGB_POINT) {
            const OBColorPoint* points = reinterpret_cast<const OBColorPoint*>(pointCloud->getData());
            for(uint32_t i = 0; i < std::min(10u, pointCount); i++) {
                std::cout << "  [" << i << "] (" << points[i].x << ", "
                          << points[i].y << ", " << points[i].z << ") RGB("
                          << (int)points[i].r << ", " << (int)points[i].g << ", " 
                          << (int)points[i].b << ")" << std::endl;
            }
        }
        
        // 保存点云到文件
        std::cout << std::endl;
        std::string filename = "pointcloud.ply";
        savePointCloudToPLY(filename, pointCloud);
        
        // 停止相机
        camera.stop();
        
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
