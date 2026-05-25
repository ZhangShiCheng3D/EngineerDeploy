// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file OrbbecDevice.h
 * @brief 设备封装类，提供设备属性和控制接口
 */

#pragma once

#include "OrbbecTypes.h"
#include <vector>
#include <map>

namespace ob_allinone {

/**
 * @brief 流配置信息
 */
struct StreamProfileInfo {
    uint32_t width;
    uint32_t height;
    uint32_t fps;
    OBFormat format;
    std::string formatStr;
    
    std::string toString() const {
        return std::to_string(width) + "x" + std::to_string(height) + "@" + 
               std::to_string(fps) + "fps [" + formatStr + "]";
    }
};

/**
 * @brief 设备封装类
 */
class OrbbecDevice {
private:
    std::shared_ptr<ob::Device> device_;     // SDK设备对象
    DeviceInfo info_;                         // 设备信息
    
public:
    /**
     * @brief 构造函数
     */
    explicit OrbbecDevice(std::shared_ptr<ob::Device> device);
    
    /**
     * @brief 析构函数
     */
    ~OrbbecDevice() = default;
    
    // 禁止拷贝，允许移动
    OrbbecDevice(const OrbbecDevice&) = delete;
    OrbbecDevice& operator=(const OrbbecDevice&) = delete;
    OrbbecDevice(OrbbecDevice&&) = default;
    OrbbecDevice& operator=(OrbbecDevice&&) = default;
    
    /**
     * @brief 获取设备信息
     */
    const DeviceInfo& getInfo() const { return info_; }
    
    /**
     * @brief 获取原始SDK设备对象
     */
    std::shared_ptr<ob::Device> getObDevice() const { return device_; }
    
    /**
     * @brief 检查设备是否有效
     */
    bool isValid() const { return device_ != nullptr; }
    
    /**
     * @brief 获取支持的传感器类型列表
     */
    std::vector<OBSensorType> getSupportedSensors() const;
    
    /**
     * @brief 检查是否支持指定传感器
     */
    bool hasSensor(OBSensorType type) const;
    
    /**
     * @brief 获取指定传感器的流配置列表
     */
    std::vector<StreamProfileInfo> getStreamProfileList(OBSensorType sensorType) const;
    
    /**
     * @brief 获取深度传感器的流配置列表
     */
    std::vector<StreamProfileInfo> getDepthStreamProfiles() const {
        return getStreamProfileList(OB_SENSOR_DEPTH);
    }
    
    /**
     * @brief 获取彩色传感器的流配置列表
     */
    std::vector<StreamProfileInfo> getColorStreamProfiles() const {
        return getStreamProfileList(OB_SENSOR_COLOR);
    }
    
    /**
     * @brief 获取红外传感器的流配置列表
     */
    std::vector<StreamProfileInfo> getIRStreamProfiles() const {
        return getStreamProfileList(OB_SENSOR_IR);
    }
    
    /**
     * @brief 设置整数类型属性
     */
    void setIntProperty(OBPropertyID propertyId, int32_t value);
    
    /**
     * @brief 获取整数类型属性
     */
    int32_t getIntProperty(OBPropertyID propertyId) const;
    
    /**
     * @brief 设置浮点类型属性
     */
    void setFloatProperty(OBPropertyID propertyId, float value);
    
    /**
     * @brief 获取浮点类型属性
     */
    float getFloatProperty(OBPropertyID propertyId) const;
    
    /**
     * @brief 设置布尔类型属性
     */
    void setBoolProperty(OBPropertyID propertyId, bool value);
    
    /**
     * @brief 获取布尔类型属性
     */
    bool getBoolProperty(OBPropertyID propertyId) const;
    
    /**
     * @brief 检查属性是否支持
     */
    bool isPropertySupported(OBPropertyID propertyId, OBPermissionType permission = OB_PERMISSION_READ_WRITE) const;
    
    /**
     * @brief 获取整数属性范围
     */
    OBIntPropertyRange getIntPropertyRange(OBPropertyID propertyId) const;
    
    /**
     * @brief 获取浮点属性范围
     */
    OBFloatPropertyRange getFloatPropertyRange(OBPropertyID propertyId) const;
    
    /**
     * @brief 设置激光功率
     * @param power 激光功率百分比 (0-100)
     */
    void setLaserPower(int power);
    
    /**
     * @brief 获取激光功率
     */
    int getLaserPower() const;
    
    /**
     * @brief 设置曝光
     * @param exposure 曝光值（微秒）
     */
    void setExposure(int exposure);
    
    /**
     * @brief 获取曝光
     */
    int getExposure() const;
    
    /**
     * @brief 设置增益
     * @param gain 增益值
     */
    void setGain(int gain);
    
    /**
     * @brief 获取增益
     */
    int getGain() const;
    
    /**
     * @brief 设置白平衡
     */
    void setWhiteBalance(int wb);
    
    /**
     * @brief 获取白平衡
     */
    int getWhiteBalance() const;
    
    /**
     * @brief 设置自动曝光
     */
    void setAutoExposure(bool enable);
    
    /**
     * @brief 获取自动曝光状态
     */
    bool getAutoExposure() const;
    
    /**
     * @brief 设置自动白平衡
     */
    void setAutoWhiteBalance(bool enable);
    
    /**
     * @brief 获取自动白平衡状态
     */
    bool getAutoWhiteBalance() const;
    
    /**
     * @brief 设置镜像
     */
    void setMirror(bool enable);
    
    /**
     * @brief 获取镜像状态
     */
    bool getMirror() const;
    
    /**
     * @brief 设置硬件D2C对齐
     */
    void setHardwareD2C(bool enable);
    
    /**
     * @brief 获取硬件D2C状态
     */
    bool getHardwareD2C() const;
    
    /**
     * @brief 设置软件滤波
     */
    void setSoftwareFilter(bool enable);
    
    /**
     * @brief 获取软件滤波状态
     */
    bool getSoftwareFilter() const;
    
    /**
     * @brief 设置全局时间戳
     * @param enable 是否启用
     */
    void enableGlobalTimestamp(bool enable);
    
    /**
     * @brief 检查是否支持全局时间戳
     */
    bool isGlobalTimestampSupported() const;
    
    /**
     * @brief 设置设备状态回调
     */
    void setDeviceStateCallback(DeviceStateCallback callback);
    
    /**
     * @brief 获取当前深度工作模式
     */
    std::string getCurrentDepthWorkMode() const;
    
    /**
     * @brief 获取支持的深度工作模式列表
     */
    std::vector<std::string> getDepthWorkModeList() const;
    
    /**
     * @brief 切换深度工作模式
     */
    void switchDepthWorkMode(const std::string& modeName);
    
    /**
     * @brief 重启设备
     */
    void reboot();
    
    /**
     * @brief 延时重启设备
     * @param delayMs 延时毫秒数
     */
    void reboot(uint32_t delayMs);
    
    /**
     * @brief 设置心跳
     * @param enable 是否启用
     */
    void enableHeartbeat(bool enable);
    
    /**
     * @brief 获取当前预设名称
     */
    std::string getCurrentPreset() const;
    
    /**
     * @brief 加载预设
     */
    void loadPreset(const std::string& presetName);
    
    /**
     * @brief 获取可用预设列表
     */
    std::vector<std::string> getAvailablePresets() const;
    
    /**
     * @brief 从JSON文件加载自定义预设
     */
    void loadPresetFromJsonFile(const std::string& filePath);
    
    /**
     * @brief 导出当前设置为预设文件
     */
    void exportSettingsAsPresetJsonFile(const std::string& filePath) const;
    
    /**
     * @brief 获取相机参数
     */
    CameraParameters getCameraParameters() const;
    
    /**
     * @brief 获取相机参数（带分辨率）
     */
    CameraParameters getCameraParameters(uint32_t colorWidth, uint32_t colorHeight, 
                                          uint32_t depthWidth, uint32_t depthHeight) const;
    
    /**
     * @brief 获取标定参数
     */
    OBCalibrationParam getCalibrationParam(std::shared_ptr<ob::Config> config);
    
    /**
     * @brief 发送原始数据并接收响应（调试用）
     */
    std::vector<uint8_t> sendAndReceiveData(const std::vector<uint8_t>& sendData);
    
    /**
     * @brief 固件更新
     * @param filePath 固件文件路径
     * @param callback 进度回调
     * @param async 是否异步执行
     */
    void updateFirmware(const std::string& filePath, 
                        std::function<void(OBFwUpdateState, const char*, uint8_t)> callback,
                        bool async = true);
};

} // namespace ob_allinone
