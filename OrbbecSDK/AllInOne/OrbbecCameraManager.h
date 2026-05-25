// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file OrbbecCameraManager.h
 * @brief Orbbec 相机管理器，用于设备发现、管理和多设备操作
 * 
 * 使用示例：
 * @code
 * OrbbecCameraManager manager;
 * 
 * // 列出所有设备
 * auto devices = manager.listDevices();
 * for(const auto& info : devices) {
 *     std::cout << info.name << std::endl;
 * }
 * 
 * // 打开指定设备
 * auto camera = manager.openDevice(0);
 * camera->start();
 * @endcode
 */

#pragma once

#include "OrbbecTypes.h"
#include "OrbbecDevice.h"
#include "OrbbecCamera.h"
#include <vector>
#include <memory>
#include <functional>
#include <map>

namespace ob_allinone {

/**
 * @brief 设备变化事件类型
 */
enum class DeviceChangeType {
    ADDED,      // 设备添加
    REMOVED     // 设备移除
};

/**
 * @brief 设备变化回调类型
 */
using DeviceChangeCallback = std::function<void(DeviceChangeType type, const DeviceInfo& info)>;

/**
 * @brief Orbbec 相机管理器
 * 
 * 负责：
 * - 设备枚举和发现
 * - 创建设备和相机实例
 * - 监控设备插拔事件
 * - 多设备管理
 */
class OrbbecCameraManager {
public:
    /**
     * @brief 构造函数
     * @param configPath 配置文件路径，空字符串使用默认配置
     */
    explicit OrbbecCameraManager(const std::string& configPath = "");
    
    /**
     * @brief 析构函数
     */
    ~OrbbecCameraManager();
    
    // 禁止拷贝，允许移动
    OrbbecCameraManager(const OrbbecCameraManager&) = delete;
    OrbbecCameraManager& operator=(const OrbbecCameraManager&) = delete;
    OrbbecCameraManager(OrbbecCameraManager&&) = default;
    OrbbecCameraManager& operator=(OrbbecCameraManager&&) = default;
    
    //=========================================================================
    // 设备枚举
    //=========================================================================
    
    /**
     * @brief 获取设备数量
     * @return 已连接的设备数量
     */
    uint32_t getDeviceCount() const;
    
    /**
     * @brief 列出所有设备信息
     * @return 设备信息列表
     */
    std::vector<DeviceInfo> listDevices() const;
    
    /**
     * @brief 获取指定索引的设备信息
     * @param index 设备索引
     * @return 设备信息
     * @throw OrbbecException 如果索引无效
     */
    DeviceInfo getDeviceInfo(uint32_t index) const;
    
    /**
     * @brief 通过序列号查找设备
     * @param serialNumber 序列号
     * @return 设备索引，如果未找到返回 -1
     */
    int findDeviceBySerialNumber(const std::string& serialNumber) const;
    
    /**
     * @brief 通过UID查找设备
     * @param uid 设备UID
     * @return 设备索引，如果未找到返回 -1
     */
    int findDeviceByUid(const std::string& uid) const;
    
    /**
     * @brief 打印设备列表到控制台
     */
    void printDeviceList() const;
    
    //=========================================================================
    // 设备打开
    //=========================================================================
    
    /**
     * @brief 打开指定索引的设备
     * @param index 设备索引
     * @return OrbbecCamera 实例
     */
    std::shared_ptr<OrbbecCamera> openDevice(uint32_t index);
    
    /**
     * @brief 打开第一个可用设备
     * @return OrbbecCamera 实例
     */
    std::shared_ptr<OrbbecCamera> openFirstDevice();
    
    /**
     * @brief 通过序列号打开设备
     * @param serialNumber 序列号
     * @return OrbbecCamera 实例，如果未找到返回 nullptr
     */
    std::shared_ptr<OrbbecCamera> openDeviceBySerialNumber(const std::string& serialNumber);
    
    /**
     * @brief 通过UID打开设备
     * @param uid 设备UID
     * @return OrbbecCamera 实例，如果未找到返回 nullptr
     */
    std::shared_ptr<OrbbecCamera> openDeviceByUid(const std::string& uid);
    
    /**
     * @brief 打开所有设备
     * @return OrbbecCamera 实例列表
     */
    std::vector<std::shared_ptr<OrbbecCamera>> openAllDevices();
    
    /**
     * @brief 创建设备对象（不创建相机）
     * @param index 设备索引
     * @return OrbbecDevice 实例
     */
    OrbbecDevicePtr createDevice(uint32_t index);
    
    /**
     * @brief 创建网络设备
     * @param ipAddress IP地址
     * @param port 端口号（默认8090）
     * @return OrbbecDevice 实例
     */
    OrbbecDevicePtr createNetDevice(const std::string& ipAddress, uint16_t port = 8090);
    
    //=========================================================================
    // 设备事件监控
    //=========================================================================
    
    /**
     * @brief 设置设备变化回调
     * @param callback 回调函数
     */
    void setDeviceChangeCallback(DeviceChangeCallback callback);
    
    /**
     * @brief 启用网络设备枚举
     * @param enable 是否启用
     */
    void enableNetDeviceEnumeration(bool enable);
    
    /**
     * @brief 强制配置网络设备IP
     * @param macAddress MAC地址
     * @param config IP配置
     * @return 是否成功
     */
    bool forceIpConfig(const std::string& macAddress, const OBNetIpConfig& config);
    
    //=========================================================================
    // 全局设置
    //=========================================================================
    
    /**
     * @brief 设置日志级别
     * @param severity 日志级别
     */
    static void setLogLevel(OBLogSeverity severity);
    
    /**
     * @brief 设置日志输出到文件
     * @param severity 日志级别
     * @param directory 日志目录
     */
    static void setLogToFile(OBLogSeverity severity, const std::string& directory);
    
    /**
     * @brief 设置日志输出到控制台
     * @param severity 日志级别
     */
    static void setLogToConsole(OBLogSeverity severity);
    
    /**
     * @brief 设置扩展目录
     * @param directory 扩展目录路径
     */
    static void setExtensionsDirectory(const std::string& directory);
    
    /**
     * @brief 释放空闲内存
     */
    void freeIdleMemory() const;
    
    /**
     * @brief 获取 SDK 版本信息
     * @return 版本字符串
     */
    static std::string getSdkVersion();
    
private:
    std::shared_ptr<ob::Context> context_;               // SDK上下文
    DeviceChangeCallback deviceChangeCallback_;          // 设备变化回调
    
    // 内部方法
    std::shared_ptr<ob::DeviceList> queryDeviceList() const;
    void onDeviceChanged(std::shared_ptr<ob::DeviceList> removed, 
                          std::shared_ptr<ob::DeviceList> added);
};

/**
 * @brief 便捷函数：获取第一个可用相机
 */
inline std::shared_ptr<OrbbecCamera> openFirstCamera() {
    OrbbecCameraManager manager;
    return manager.openFirstDevice();
}

/**
 * @brief 便捷函数：列出所有设备
 */
inline std::vector<DeviceInfo> listAllDevices() {
    OrbbecCameraManager manager;
    return manager.listDevices();
}

} // namespace ob_allinone
