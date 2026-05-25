// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file OrbbecCamera.h
 * @brief Orbbec 相机主类，提供高级易用的 API 接口
 * 
 * 使用示例：
 * @code
 * // 快速开始 - 使用默认配置
 * OrbbecCamera camera;
 * camera.start();
 * auto frameSet = camera.waitForFrames();
 * // 处理帧...
 * camera.stop();
 * 
 * // 自定义配置
 * OrbbecCamera camera;
 * camera.enableDepthStream(640, 480, 30);
 * camera.enableColorStream(1280, 720, 30);
 * camera.setAlignMode(AlignMode::D2C);
 * camera.start();
 * @endcode
 */

#pragma once

#include "OrbbecTypes.h"
#include "OrbbecFrame.h"
#include "OrbbecDevice.h"
#include <atomic>
#include <thread>
#include <condition_variable>

namespace ob_allinone {

/**
 * @brief Orbbec 相机主类
 * 
 * 这是主要的用户接口类，封装了 Pipeline、Config 和 Device 的复杂操作，
 * 提供简洁易用的 API 用于：
 * - 设备发现和管理
 * - 流配置和启动
 * - 帧捕获（同步/异步）
 * - 对齐和同步
 * - 相机参数获取
 */
class OrbbecCamera {
public:
    /**
     * @brief 构造函数 - 自动发现并使用第一个可用设备
     */
    OrbbecCamera();
    
    /**
     * @brief 构造函数 - 使用指定的设备
     */
    explicit OrbbecCamera(OrbbecDevicePtr device);
    
    /**
     * @brief 析构函数 - 自动停止流并释放资源
     */
    ~OrbbecCamera();
    
    // 禁止拷贝，允许移动
    OrbbecCamera(const OrbbecCamera&) = delete;
    OrbbecCamera& operator=(const OrbbecCamera&) = delete;
    OrbbecCamera(OrbbecCamera&&) = default;
    OrbbecCamera& operator=(OrbbecCamera&&) = default;
    
    //=========================================================================
    // 静态工厂方法
    //=========================================================================
    
    /**
     * @brief 创建相机实例（自动打开第一个可用设备）
     * @return 相机智能指针，失败返回 nullptr
     * 
     * 使用示例：
     * @code
     * auto camera = OrbbecCamera::create();
     * if(camera) {
     *     camera->start();
     * }
     * @endcode
     */
    static std::shared_ptr<OrbbecCamera> create();
    
    /**
     * @brief 创建并配置为 RGBD 模式的相机
     * @return 配置好的相机智能指针
     * 
     * 使用示例：
     * @code
     * auto camera = OrbbecCamera::createRGBD();
     * camera->start();  // 直接开始捕获 RGBD 帧
     * @endcode
     */
    static std::shared_ptr<OrbbecCamera> createRGBD();
    
    /**
     * @brief 创建并配置为仅深度模式的相机
     * @param width 宽度，默认640
     * @param height 高度，默认480
     * @param fps 帧率，默认30
     * @return 配置好的相机智能指针
     */
    static std::shared_ptr<OrbbecCamera> createDepthOnly(uint32_t width = 640, 
                                                          uint32_t height = 480, 
                                                          uint32_t fps = 30);
    
    /**
     * @brief 创建并配置为仅彩色模式的相机
     * @param width 宽度，默认1280
     * @param height 高度，默认720
     * @param fps 帧率，默认30
     * @return 配置好的相机智能指针
     */
    static std::shared_ptr<OrbbecCamera> createColorOnly(uint32_t width = 1280,
                                                          uint32_t height = 720,
                                                          uint32_t fps = 30);
    
    /**
     * @brief 通过设备索引创建相机
     * @param index 设备索引
     * @return 相机智能指针
     */
    static std::shared_ptr<OrbbecCamera> createFromIndex(uint32_t index);
    
    /**
     * @brief 通过序列号创建相机
     * @param serialNumber 设备序列号
     * @return 相机智能指针
     */
    static std::shared_ptr<OrbbecCamera> createFromSerialNumber(const std::string& serialNumber);
    
    //=========================================================================
    // 设备相关
    //=========================================================================
    
    /**
     * @brief 获取关联的设备对象
     */
    OrbbecDevicePtr getDevice() const;
    
    /**
     * @brief 检查相机是否已初始化（有有效设备）
     */
    bool isInitialized() const;
    
    /**
     * @brief 检查是否正在流式传输
     */
    bool isStreaming() const;
    
    //=========================================================================
    // 流配置 - 在 start() 之前调用
    //=========================================================================
    
    /**
     * @brief 启用深度流
     * @param width 宽度，0表示默认
     * @param height 高度，0表示默认
     * @param fps 帧率，0表示默认
     * @param format 像素格式
     */
    void enableDepthStream(uint32_t width = 0, uint32_t height = 0, 
                           uint32_t fps = 0, OBFormat format = OB_FORMAT_ANY);
    
    /**
     * @brief 启用彩色流
     * @param width 宽度，0表示默认
     * @param height 高度，0表示默认
     * @param fps 帧率，0表示默认
     * @param format 像素格式
     */
    void enableColorStream(uint32_t width = 0, uint32_t height = 0,
                           uint32_t fps = 0, OBFormat format = OB_FORMAT_ANY);
    
    /**
     * @brief 启用红外流
     * @param width 宽度，0表示默认
     * @param height 高度，0表示默认
     * @param fps 帧率，0表示默认
     * @param format 像素格式
     */
    void enableIRStream(uint32_t width = 0, uint32_t height = 0,
                        uint32_t fps = 0, OBFormat format = OB_FORMAT_ANY);
    
    /**
     * @brief 启用左红外流（双目设备）
     */
    void enableIRLeftStream(uint32_t width = 0, uint32_t height = 0,
                            uint32_t fps = 0, OBFormat format = OB_FORMAT_ANY);
    
    /**
     * @brief 启用右红外流（双目设备）
     */
    void enableIRRightStream(uint32_t width = 0, uint32_t height = 0,
                             uint32_t fps = 0, OBFormat format = OB_FORMAT_ANY);
    
    /**
     * @brief 启用加速度计流
     * @param fullScaleRange 量程
     * @param sampleRate 采样率
     */
    void enableAccelStream(OBAccelFullScaleRange fullScaleRange = OB_ACCEL_FULL_SCALE_RANGE_ANY,
                           OBAccelSampleRate sampleRate = OB_ACCEL_SAMPLE_RATE_ANY);
    
    /**
     * @brief 启用陀螺仪流
     * @param fullScaleRange 量程
     * @param sampleRate 采样率
     */
    void enableGyroStream(OBGyroFullScaleRange fullScaleRange = OB_GYRO_FULL_SCALE_RANGE_ANY,
                          OBGyroSampleRate sampleRate = OB_GYRO_SAMPLE_RATE_ANY);
    
    /**
     * @brief 启用所有可用流（使用默认配置）
     */
    void enableAllStreams();
    
    /**
     * @brief 禁用指定类型的流
     */
    void disableStream(OBStreamType streamType);
    
    /**
     * @brief 禁用所有流
     */
    void disableAllStreams();
    
    /**
     * @brief 获取已启用的流类型列表
     */
    std::vector<OBStreamType> getEnabledStreams() const;
    
    //=========================================================================
    // 高级配置
    //=========================================================================
    
    /**
     * @brief 设置对齐模式
     * @param mode 对齐模式
     */
    void setAlignMode(AlignMode mode);
    
    /**
     * @brief 获取当前对齐模式
     */
    AlignMode getAlignMode() const;
    
    /**
     * @brief 设置是否需要在 D2C 后缩放深度
     */
    void setDepthScaleAfterAlign(bool enable);
    
    /**
     * @brief 启用帧同步
     */
    void enableFrameSync();
    
    /**
     * @brief 禁用帧同步
     */
    void disableFrameSync();
    
    /**
     * @brief 设置帧聚合输出模式
     */
    void setFrameAggregateOutputMode(OBFrameAggregateOutputMode mode);
    
    //=========================================================================
    // 流控制
    //=========================================================================
    
    /**
     * @brief 启动相机流
     * @throw OrbbecException 如果启动失败
     */
    void start();
    
    /**
     * @brief 使用回调方式启动相机流
     * @param callback 帧集合回调函数
     */
    void start(FrameSetCallback callback);
    
    /**
     * @brief 停止相机流
     */
    void stop();
    
    /**
     * @brief 重启相机流（使用当前配置重新启动）
     */
    void restart();
    
    //=========================================================================
    // 帧捕获 - 同步方式
    //=========================================================================
    
    /**
     * @brief 等待帧集合
     * @param timeoutMs 超时时间（毫秒），默认1000ms
     * @return 帧集合，超时返回 nullptr
     */
    FrameSetPtr waitForFrames(uint32_t timeoutMs = 1000);
    
    /**
     * @brief 等待深度帧
     * @param timeoutMs 超时时间（毫秒）
     * @return 深度帧，如果没有启用深度流或超时返回 nullptr
     */
    DepthFramePtr waitForDepthFrame(uint32_t timeoutMs = 1000);
    
    /**
     * @brief 等待彩色帧
     * @param timeoutMs 超时时间（毫秒）
     * @return 彩色帧，如果没有启用彩色流或超时返回 nullptr
     */
    ColorFramePtr waitForColorFrame(uint32_t timeoutMs = 1000);
    
    /**
     * @brief 等待红外帧
     * @param timeoutMs 超时时间（毫秒）
     * @return 红外帧，如果没有启用红外流或超时返回 nullptr
     */
    IRFramePtr waitForIRFrame(uint32_t timeoutMs = 1000);
    
    /**
     * @brief 尝试获取帧（非阻塞）
     * @return 帧集合，如果没有可用帧返回 nullptr
     */
    FrameSetPtr tryGetFrames();
    
    //=========================================================================
    // 帧捕获 - 回调方式
    //=========================================================================
    
    /**
     * @brief 设置帧集合回调
     * @param callback 回调函数
     */
    void setFramesetCallback(FrameSetCallback callback);
    
    /**
     * @brief 设置深度帧回调
     * @param callback 回调函数
     */
    void setDepthFrameCallback(DepthFrameCallback callback);
    
    /**
     * @brief 设置彩色帧回调
     * @param callback 回调函数
     */
    void setColorFrameCallback(ColorFrameCallback callback);
    
    /**
     * @brief 设置红外帧回调
     * @param callback 回调函数
     */
    void setIRFrameCallback(IRFrameCallback callback);
    
    /**
     * @brief 清除所有回调
     */
    void clearCallbacks();
    
    //=========================================================================
    // 相机参数
    //=========================================================================
    
    /**
     * @brief 获取相机参数
     * @return 相机参数结构体
     */
    CameraParameters getCameraParameters();
    
    /**
     * @brief 获取相机参数（指定分辨率）
     */
    CameraParameters getCameraParameters(uint32_t colorWidth, uint32_t colorHeight,
                                          uint32_t depthWidth, uint32_t depthHeight);
    
    /**
     * @brief 获取标定参数
     */
    OBCalibrationParam getCalibrationParam();
    
    /**
     * @brief 获取深度内参
     */
    OBCameraIntrinsic getDepthIntrinsic();
    
    /**
     * @brief 获取彩色内参
     */
    OBCameraIntrinsic getColorIntrinsic();
    
    /**
     * @brief 获取深度到彩色的外参
     */
    OBCameraExtrinsic getDepthToColorExtrinsic();
    
    /**
     * @brief 获取彩色到深度的外参
     */
    OBCameraExtrinsic getColorToDepthExtrinsic();
    
    //=========================================================================
    // 点云生成
    //=========================================================================
    
    /**
     * @brief 创建点云过滤器
     * @return 点云过滤器
     */
    std::shared_ptr<ob::PointCloudFilter> createPointCloudFilter();
    
    /**
     * @brief 从深度帧生成点云
     * @param depthFrame 深度帧
     * @param colorFrame 可选的彩色帧（用于彩色点云）
     * @return 点云帧
     */
    FramePtr generatePointCloud(DepthFramePtr depthFrame, ColorFramePtr colorFrame = nullptr);
    
    /**
     * @brief 从对齐后的帧集合生成点云
     * @param frameSet 帧集合（需要包含深度帧，可选彩色帧）
     * @return 点云帧
     */
    FramePtr generatePointCloud(FrameSetPtr frameSet);
    
    //=========================================================================
    // 便捷方法
    //=========================================================================
    
    /**
     * @brief 快速配置 - RGBD 模式（640x480深度 + 1280x720彩色）
     */
    void setupForRGBD();
    
    /**
     * @brief 快速配置 - 仅深度模式
     */
    void setupForDepthOnly(uint32_t width = 640, uint32_t height = 480, uint32_t fps = 30);
    
    /**
     * @brief 快速配置 - 仅彩色模式
     */
    void setupForColorOnly(uint32_t width = 1280, uint32_t height = 720, uint32_t fps = 30);
    
    /**
     * @brief 快速配置 - 深度 + 红外模式
     */
    void setupForDepthIR(uint32_t width = 640, uint32_t height = 480, uint32_t fps = 30);
    
    /**
     * @brief 快速配置 - 所有流
     */
    void setupForAllStreams();
    
private:
    // SDK 对象
    std::unique_ptr<ob::Pipeline> pipeline_;           // Pipeline
    std::shared_ptr<ob::Config> config_;               // 配置
    OrbbecDevicePtr device_;                            // 设备封装
    
    // 状态
    std::atomic<bool> isStreaming_{false};
    std::atomic<bool> isInitialized_{false};
    AlignMode alignMode_ = AlignMode::DISABLE;
    
    // 回调
    FrameSetCallback framesetCallback_;
    DepthFrameCallback depthCallback_;
    ColorFrameCallback colorCallback_;
    IRFrameCallback irCallback_;
    
    // 内部方法
    void init();                                        // 初始化
    void createDefaultConfig();                         // 创建默认配置
    void onFramesetReceived(std::shared_ptr<ob::FrameSet> obFrameSet);
    
    // 点云过滤器
    std::shared_ptr<ob::PointCloudFilter> pointCloudFilter_;
};

} // namespace ob_allinone
