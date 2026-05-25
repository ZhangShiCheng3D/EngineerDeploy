// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file OrbbecAllInOne.h
 * @brief Orbbec SDK All-in-One 封装主头文件
 * 
 * 这是唯一需要包含的头文件，包含所有功能：
 * - OrbbecTypes: 类型定义和工具函数
 * - OrbbecFrame: 帧数据封装
 * - OrbbecDevice: 设备封装
 * - OrbbecCamera: 相机主类
 * - OrbbecCameraManager: 设备管理器
 * 
 * 使用示例 - 极简模式：
 * @code
 * #include <OrbbecAllInOne.h>
 * using namespace ob_allinone;
 * 
 * int main() {
 *     // 方法1: 极简方式 - 一行代码开始捕获
 *     auto camera = OrbbecCamera::create();
 *     camera->start();
 *     auto frames = camera->waitForFrames();
 *     
 *     // 方法2: 使用全局快捷函数
 *     auto cam = obOpenCamera();  // 打开默认相机
 *     cam->setupForRGBD();         // RGBD配置
 *     cam->start();
 *     
 *     // 方法3: 完整控制
 *     OrbbecCameraManager mgr;
 *     auto devices = mgr.listDevices();
 *     auto cam2 = mgr.openDevice(0);
 *     cam2->enableDepthStream(640, 480);
 *     cam2->enableColorStream(1280, 720);
 *     cam2->start();
 *     
 *     return 0;
 * }
 * @endcode
 */

#pragma once

// 版本定义
#define ORBBEC_ALLINONE_VERSION_MAJOR 1
#define ORBBEC_ALLINONE_VERSION_MINOR 0
#define ORBBEC_ALLINONE_VERSION_PATCH 0
#define ORBBEC_ALLINONE_VERSION "1.0.0"

// 包含所有组件
#include "OrbbecTypes.h"
#include "OrbbecFrame.h"
#include "OrbbecDevice.h"
#include "OrbbecCamera.h"
#include "OrbbecCameraManager.h"

#include <memory>
#include <vector>
#include <string>

/**
 * @namespace ob_allinone
 * @brief OrbbecAllInOne 命名空间
 * 
 * 所有封装类都在这个命名空间中定义
 */
namespace ob_allinone {

// =============================================================================
// 全局类型别名 - 便于使用
// =============================================================================

using Camera = OrbbecCamera;
using CameraPtr = std::shared_ptr<OrbbecCamera>;
using Device = OrbbecDevice;
using DevicePtr = OrbbecDevicePtr;
using CameraManager = OrbbecCameraManager;

// =============================================================================
// 全局便捷函数 - 极简API
// =============================================================================

/**
 * @brief 打开默认相机（第一个可用设备）
 * @return 相机对象，如果失败返回 nullptr
 * 
 * 使用示例：
 * @code
 * auto camera = ob_allinone::obOpenCamera();
 * if(camera) {
 *     camera->start();
 * }
 * @endcode
 */
inline CameraPtr obOpenCamera() {
    try {
        return std::make_shared<OrbbecCamera>();
    }
    catch(...) {
        return nullptr;
    }
}

/**
 * @brief 打开指定索引的相机
 * @param index 设备索引
 * @return 相机对象，如果失败返回 nullptr
 */
inline CameraPtr obOpenCamera(int index) {
    try {
        OrbbecCameraManager manager;
        return manager.openDevice(static_cast<uint32_t>(index));
    }
    catch(...) {
        return nullptr;
    }
}

/**
 * @brief 打开指定序列号的相机
 * @param serialNumber 设备序列号
 * @return 相机对象，如果失败返回 nullptr
 */
inline CameraPtr obOpenCamera(const std::string& serialNumber) {
    try {
        OrbbecCameraManager manager;
        return manager.openDeviceBySerialNumber(serialNumber);
    }
    catch(...) {
        return nullptr;
    }
}

/**
 * @brief 创建 RGBD 配置的相机
 * @return 配置好的相机对象
 * 
 * 使用示例：
 * @code
 * auto camera = ob_allinone::obCreateRGBDCamera();
 * camera->start();
 * // 直接开始捕获 RGBD 帧
 * @endcode
 */
inline CameraPtr obCreateRGBDCamera() {
    auto camera = obOpenCamera();
    if(camera) {
        camera->setupForRGBD();
    }
    return camera;
}

/**
 * @brief 创建仅深度模式的相机
 * @param width 宽度
 * @param height 高度
 * @param fps 帧率
 * @return 配置好的相机对象
 */
inline CameraPtr obCreateDepthCamera(uint32_t width = 640, uint32_t height = 480, 
                                      uint32_t fps = 30) {
    auto camera = obOpenCamera();
    if(camera) {
        camera->setupForDepthOnly(width, height, fps);
    }
    return camera;
}

/**
 * @brief 创建仅彩色模式的相机
 * @param width 宽度
 * @param height 高度
 * @param fps 帧率
 * @return 配置好的相机对象
 */
inline CameraPtr obCreateColorCamera(uint32_t width = 1280, uint32_t height = 720,
                                      uint32_t fps = 30) {
    auto camera = obOpenCamera();
    if(camera) {
        camera->setupForColorOnly(width, height, fps);
    }
    return camera;
}

/**
 * @brief 列出所有可用设备
 * @return 设备信息列表
 * 
 * 使用示例：
 * @code
 * auto devices = ob_allinone::obListDevices();
 * for(const auto& dev : devices) {
 *     std::cout << dev.name << std::endl;
 * }
 * @endcode
 */
inline std::vector<DeviceInfo> obListDevices() {
    OrbbecCameraManager manager;
    return manager.listDevices();
}

/**
 * @brief 获取设备数量
 * @return 已连接的设备数量
 */
inline uint32_t obGetDeviceCount() {
    OrbbecCameraManager manager;
    return manager.getDeviceCount();
}

/**
 * @brief 打印设备列表到控制台
 */
inline void obPrintDevices() {
    OrbbecCameraManager manager;
    manager.printDeviceList();
}

/**
 * @brief 检查是否有设备连接
 * @return 如果有设备返回 true
 */
inline bool obHasDevice() {
    return obGetDeviceCount() > 0;
}

/**
 * @brief 打开所有设备
 * @return 相机对象列表
 */
inline std::vector<CameraPtr> obOpenAllCameras() {
    OrbbecCameraManager manager;
    return manager.openAllDevices();
}

// =============================================================================
// 全局配置函数
// =============================================================================

/**
 * @brief 设置全局日志级别
 * @param severity 日志级别
 */
inline void obSetLogLevel(OBLogSeverity severity) {
    OrbbecCameraManager::setLogLevel(severity);
}

/**
 * @brief 设置日志输出到控制台
 * @param severity 日志级别
 */
inline void obSetLogToConsole(OBLogSeverity severity = OB_LOG_SEVERITY_INFO) {
    OrbbecCameraManager::setLogToConsole(severity);
}

/**
 * @brief 设置日志输出到文件
 * @param severity 日志级别
 * @param directory 日志目录
 */
inline void obSetLogToFile(OBLogSeverity severity, const std::string& directory) {
    OrbbecCameraManager::setLogToFile(severity, directory);
}

/**
 * @brief 获取 SDK 版本字符串
 * @return 版本字符串
 */
inline std::string obGetVersion() {
    return ORBBEC_ALLINONE_VERSION;
}

/**
 * @brief 获取底层 SDK 版本
 * @return SDK 版本字符串
 */
inline std::string obGetSdkVersion() {
    return OrbbecCameraManager::getSdkVersion();
}

// =============================================================================
// 全局工具函数
// =============================================================================

/**
 * @brief 保存深度帧为 PNG 图像（16位）
 * @param filename 文件名
 * @param frame 深度帧
 * @return 是否成功
 * 
 * @note 需要链接 libpng 库
 */
bool obSaveDepthAsPNG(const std::string& filename, DepthFramePtr frame);

/**
 * @brief 保存彩色帧为 JPEG 图像
 * @param filename 文件名
 * @param frame 彩色帧
 * @param quality JPEG质量 (1-100)
 * @return 是否成功
 * 
 * @note 需要链接 libjpeg 库
 */
bool obSaveColorAsJPEG(const std::string& filename, ColorFramePtr frame, int quality = 95);

/**
 * @brief 保存点云为 PLY 文件
 * @param filename 文件名
 * @param pointCloud 点云帧
 * @return 是否成功
 */
inline bool obSavePointCloud(const std::string& filename, FramePtr pointCloud) {
    if(!pointCloud || !pointCloud->isValid()) {
        return false;
    }
    
    std::ofstream file(filename);
    if(!file.is_open()) {
        return false;
    }
    
    OBFormat format = pointCloud->getFormat();
    const uint8_t* data = pointCloud->getData();
    uint32_t dataSize = pointCloud->getDataSize();
    
    if(!data || dataSize == 0) {
        return false;
    }
    
    uint32_t pointCount = 0;
    if(format == OB_FORMAT_POINT) {
        pointCount = dataSize / sizeof(OBPoint);
    }
    else if(format == OB_FORMAT_RGB_POINT) {
        pointCount = dataSize / sizeof(OBColorPoint);
    }
    else {
        return false;
    }
    
    // PLY 头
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
    
    file << std::fixed << std::setprecision(6);
    
    if(format == OB_FORMAT_POINT) {
        const OBPoint* points = reinterpret_cast<const OBPoint*>(data);
        for(uint32_t i = 0; i < pointCount; i++) {
            if(points[i].z > 0) {
                file << points[i].x << " " << points[i].y << " " << points[i].z << std::endl;
            }
        }
    }
    else if(format == OB_FORMAT_RGB_POINT) {
        const OBColorPoint* points = reinterpret_cast<const OBColorPoint*>(data);
        for(uint32_t i = 0; i < pointCount; i++) {
            if(points[i].z > 0) {
                file << points[i].x << " " << points[i].y << " " << points[i].z << " "
                     << (int)points[i].r << " " << (int)points[i].g << " " << (int)points[i].b
                     << std::endl;
            }
        }
    }
    
    return true;
}

// =============================================================================
// 扩展 OrbbecCamera 类 - 添加静态工厂方法
// =============================================================================

// 在 OrbbecCamera 类定义后添加静态方法（通过内联函数实现）
// 这些函数在 OrbbecCamera.h 中声明，在这里提供实现

/**
 * @brief 创建相机实例的静态方法（需要在 OrbbecCamera.h 中添加声明）
 */
// 在 OrbbecCamera.h 的 public 部分添加：
// static std::shared_ptr<OrbbecCamera> create();
// static std::shared_ptr<OrbbecCamera> createRGBD();
// static std::shared_ptr<OrbbecCamera> createDepthOnly(uint32_t w=640, uint32_t h=480, uint32_t fps=30);
// static std::shared_ptr<OrbbecCamera> createColorOnly(uint32_t w=1280, uint32_t h=720, uint32_t fps=30);

} // namespace ob_allinone

// =============================================================================
// 使用建议宏
// =============================================================================

/**
 * @brief 简化命名空间使用的宏
 * 
 * 在 .cpp 文件中使用：
 * @code
 * USE_OB_ALLINONE;
 * 
 * int main() {
 *     auto camera = obOpenCamera();
 *     camera->start();
 *     return 0;
 * }
 * @endcode
 */
#define USE_OB_ALLINONE using namespace ob_allinone;

/**
 * @brief 极简程序入口宏
 * 
 * 使用示例：
 * @code
 * OB_MAIN {
 *     auto camera = obOpenCamera();
 *     if(!camera) return -1;
 *     
 *     camera->setupForRGBD();
 *     camera->start();
 *     
 *     for(int i = 0; i < 100; i++) {
 *         auto frames = camera->waitForFrames();
 *         // 处理帧...
 *     }
 *     
 *     camera->stop();
 *     return 0;
 * }
 * @endcode
 */
#define OB_MAIN int main(int argc, char** argv) try

/**
 * @brief 异常处理宏
 * 
 * 使用示例：
 * @code
 * OB_MAIN {
 *     // 你的代码
 *     return 0;
 * } OB_CATCH
 * @endcode
 */
#define OB_CATCH \
    catch(const ob_allinone::OrbbecException& e) { \
        std::cerr << "OrbbecException: " << e.what() << std::endl; \
        return -1; \
    } \
    catch(const std::exception& e) { \
        std::cerr << "Exception: " << e.what() << std::endl; \
        return -1; \
    }
