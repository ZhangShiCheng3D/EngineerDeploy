// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file OrbbecTypes.h
 * @brief 自定义类型定义和结构体，用于 Orbbec SDK 的面向对象封装
 */

#pragma once

#include <libobsensor/ObSensor.hpp>
#include <functional>
#include <memory>
#include <string>
#include <vector>
#include <map>

namespace ob_allinone {

// 前置声明
class Frame;
class VideoFrame;
class DepthFrame;
class ColorFrame;
class IRFrame;
class FrameSet;
class OrbbecDevice;
class OrbbecCamera;

// 智能指针类型定义
using FramePtr = std::shared_ptr<Frame>;
using VideoFramePtr = std::shared_ptr<VideoFrame>;
using DepthFramePtr = std::shared_ptr<DepthFrame>;
using ColorFramePtr = std::shared_ptr<ColorFrame>;
using IRFramePtr = std::shared_ptr<IRFrame>;
using FrameSetPtr = std::shared_ptr<FrameSet>;
using OrbbecDevicePtr = std::shared_ptr<OrbbecDevice>;
using OrbbecCameraPtr = std::shared_ptr<OrbbecCamera>;

/**
 * @brief 流配置结构体
 */
struct StreamConfig {
    uint32_t width = 0;           // 宽度，0表示使用默认值
    uint32_t height = 0;          // 高度，0表示使用默认值
    uint32_t fps = 0;             // 帧率，0表示使用默认值
    OBFormat format = OB_FORMAT_ANY;  // 像素格式
    
    StreamConfig() = default;
    StreamConfig(uint32_t w, uint32_t h, uint32_t f = 30, OBFormat fmt = OB_FORMAT_ANY)
        : width(w), height(h), fps(f), format(fmt) {}
};

/**
 * @brief 设备信息结构体
 */
struct DeviceInfo {
    std::string name;             // 设备名称
    std::string serialNumber;     // 序列号
    std::string firmwareVersion;  // 固件版本
    std::string connectionType;   // 连接类型 (USB/Ethernet)
    std::string ipAddress;        // IP地址 (网络设备)
    int pid = 0;                  // 产品ID
    int vid = 0;                  // 厂商ID
    std::string uid;              // 唯一标识符
    
    std::string toString() const {
        return "Device: " + name + 
               "\n  Serial: " + serialNumber + 
               "\n  Firmware: " + firmwareVersion +
               "\n  Connection: " + connectionType +
               "\n  PID/VID: " + std::to_string(pid) + "/" + std::to_string(vid);
    }
};

/**
 * @brief 相机参数结构体
 */
struct CameraParameters {
    OBCameraParam params;         // 原始相机参数
    
    // 便捷访问方法
    float depthFx() const { return params.depthIntrinsic.fx; }
    float depthFy() const { return params.depthIntrinsic.fy; }
    float depthCx() const { return params.depthIntrinsic.cx; }
    float depthCy() const { return params.depthIntrinsic.cy; }
    
    float colorFx() const { return params.rgbIntrinsic.fx; }
    float colorFy() const { return params.rgbIntrinsic.fy; }
    float colorCx() const { return params.rgbIntrinsic.cx; }
    float colorCy() const { return params.rgbIntrinsic.cy; }
};

/**
 * @brief IMU数据结构体
 */
struct IMUData {
    float accelX = 0, accelY = 0, accelZ = 0;  // 加速度 (m/s^2)
    float gyroX = 0, gyroY = 0, gyroZ = 0;     // 陀螺仪 (rad/s)
    float temperature = 0;                      // 温度 (摄氏度)
    uint64_t timestampUs = 0;                   // 时间戳 (微秒)
};

/**
 * @brief 点云数据结构体
 */
struct Point3D {
    float x, y, z;              // 3D坐标 (毫米)
    uint8_t r = 0, g = 0, b = 0; // 颜色 (可选)
};

/**
 * @brief 对齐模式枚举
 */
enum class AlignMode {
    DISABLE = 0,                    // 不对齐
    D2C = 1,                        // 深度对齐到彩色
    C2D = 2,                        // 彩色对齐到深度
    HARDWARE_D2C = 3,               // 硬件D2C对齐
    HARDWARE_C2D = 4                // 硬件C2D对齐
};

/**
 * @brief 流类型枚举
 */
enum class StreamType {
    DEPTH = OB_STREAM_DEPTH,
    COLOR = OB_STREAM_COLOR,
    IR = OB_STREAM_IR,
    IR_LEFT = OB_STREAM_IR_LEFT,
    IR_RIGHT = OB_STREAM_IR_RIGHT,
    ACCEL = OB_STREAM_ACCEL,
    GYRO = OB_STREAM_GYRO
};

/**
 * @brief 回调函数类型定义
 */
using FrameSetCallback = std::function<void(FrameSetPtr)>;
using DepthFrameCallback = std::function<void(DepthFramePtr)>;
using ColorFrameCallback = std::function<void(ColorFramePtr)>;
using IRFrameCallback = std::function<void(IRFramePtr)>;
using IMUCallback = std::function<void(const IMUData&)>;
using DeviceStateCallback = std::function<void(OBDeviceState state, const std::string& message)>;

/**
 * @brief 异常类
 */
class OrbbecException : public std::exception {
private:
    std::string message_;
    std::string function_;
    OBExceptionType type_;

public:
    OrbbecException(const std::string& msg, const std::string& func, OBExceptionType type)
        : message_(msg), function_(func), type_(type) {}
    
    const char* what() const noexcept override {
        return message_.c_str();
    }
    
    const std::string& getFunction() const { return function_; }
    OBExceptionType getType() const { return type_; }
};

/**
 * @brief 工具函数：转换OB异常
 */
inline void checkError(ob_error** error) {
    if(error && *error) {
        std::string msg = ob_error_get_message(*error);
        std::string func = ob_error_get_function(*error);
        OBExceptionType type = ob_error_get_exception_type(*error);
        ob_delete_error(*error);
        *error = nullptr;
        throw OrbbecException(msg, func, type);
    }
}

/**
 * @brief 工具函数：将SDK帧类型转换为字符串
 */
inline std::string frameTypeToString(OBFrameType type) {
    switch(type) {
        case OB_FRAME_DEPTH: return "Depth";
        case OB_FRAME_COLOR: return "Color";
        case OB_FRAME_IR: return "IR";
        case OB_FRAME_IR_LEFT: return "IR Left";
        case OB_FRAME_IR_RIGHT: return "IR Right";
        case OB_FRAME_ACCEL: return "Accel";
        case OB_FRAME_GYRO: return "Gyro";
        case OB_FRAME_POINTS: return "PointCloud";
        case OB_FRAME_SET: return "FrameSet";
        default: return "Unknown";
    }
}

/**
 * @brief 工具函数：将格式转换为字符串
 */
inline std::string formatToString(OBFormat format) {
    switch(format) {
        case OB_FORMAT_Y8: return "Y8";
        case OB_FORMAT_Y10: return "Y10";
        case OB_FORMAT_Y11: return "Y11";
        case OB_FORMAT_Y12: return "Y12";
        case OB_FORMAT_Y14: return "Y14";
        case OB_FORMAT_Y16: return "Y16";
        case OB_FORMAT_Z16: return "Z16";
        case OB_FORMAT_RGB: return "RGB";
        case OB_FORMAT_BGR: return "BGR";
        case OB_FORMAT_RGBA: return "RGBA";
        case OB_FORMAT_BGRA: return "BGRA";
        case OB_FORMAT_MJPG: return "MJPG";
        case OB_FORMAT_POINT: return "POINT";
        case OB_FORMAT_RGB_POINT: return "RGB_POINT";
        default: return "Unknown";
    }
}

} // namespace ob_allinone
