// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

/**
 * @file OrbbecFrame.h
 * @brief 帧数据封装类，提供更便捷的帧数据访问接口
 */

#pragma once

#include "OrbbecTypes.h"
#include <vector>

namespace ob_allinone {

/**
 * @brief 基础帧类
 */
class Frame {
protected:
    std::shared_ptr<ob::Frame> obFrame_;  // SDK帧对象
    
public:
    explicit Frame(std::shared_ptr<ob::Frame> frame) : obFrame_(frame) {}
    virtual ~Frame() = default;
    
    // 禁止拷贝，允许移动
    Frame(const Frame&) = delete;
    Frame& operator=(const Frame&) = delete;
    Frame(Frame&&) = default;
    Frame& operator=(Frame&&) = default;
    
    /**
     * @brief 获取帧类型
     */
    OBFrameType getType() const {
        return obFrame_ ? obFrame_->getType() : OB_FRAME_UNKNOWN;
    }
    
    /**
     * @brief 获取数据格式
     */
    OBFormat getFormat() const {
        return obFrame_ ? obFrame_->getFormat() : OB_FORMAT_UNKNOWN;
    }
    
    /**
     * @brief 获取帧索引
     */
    uint64_t getIndex() const {
        return obFrame_ ? obFrame_->getIndex() : 0;
    }
    
    /**
     * @brief 获取时间戳（微秒）
     */
    uint64_t getTimestampUs() const {
        return obFrame_ ? obFrame_->getTimeStampUs() : 0;
    }
    
    /**
     * @brief 获取系统时间戳（微秒）
     */
    uint64_t getSystemTimestampUs() const {
        return obFrame_ ? obFrame_->getSystemTimeStampUs() : 0;
    }
    
    /**
     * @brief 获取全局时间戳（微秒）
     */
    uint64_t getGlobalTimestampUs() const {
        return obFrame_ ? obFrame_->getGlobalTimeStampUs() : 0;
    }
    
    /**
     * @brief 获取原始数据指针
     */
    const uint8_t* getData() const {
        return obFrame_ ? obFrame_->getData() : nullptr;
    }
    
    /**
     * @brief 获取数据大小（字节）
     */
    uint32_t getDataSize() const {
        return obFrame_ ? obFrame_->getDataSize() : 0;
    }
    
    /**
     * @brief 获取原始SDK帧对象
     */
    std::shared_ptr<ob::Frame> getObFrame() const {
        return obFrame_;
    }
    
    /**
     * @brief 检查是否有效
     */
    bool isValid() const {
        return obFrame_ != nullptr;
    }
    
    /**
     * @brief 转换为特定类型
     */
    template<typename T>
    std::shared_ptr<T> as() {
        if(!obFrame_) return nullptr;
        auto ptr = std::dynamic_pointer_cast<T>(shared_from_this());
        return ptr;
    }
    
    // 使能shared_from_this
    std::shared_ptr<Frame> shared_from_this() {
        return std::shared_ptr<Frame>(this);
    }
};

/**
 * @brief 视频帧基类
 */
class VideoFrame : public Frame {
public:
    explicit VideoFrame(std::shared_ptr<ob::Frame> frame) : Frame(frame) {}
    
    /**
     * @brief 获取宽度
     */
    uint32_t getWidth() const {
        if(!obFrame_) return 0;
        auto videoFrame = obFrame_->as<ob::VideoFrame>();
        return videoFrame ? videoFrame->getWidth() : 0;
    }
    
    /**
     * @brief 获取高度
     */
    uint32_t getHeight() const {
        if(!obFrame_) return 0;
        auto videoFrame = obFrame_->as<ob::VideoFrame>();
        return videoFrame ? videoFrame->getHeight() : 0;
    }
    
    /**
     * @brief 获取像素可用位数
     */
    uint8_t getPixelAvailableBitSize() const {
        if(!obFrame_) return 0;
        auto videoFrame = obFrame_->as<ob::VideoFrame>();
        return videoFrame ? videoFrame->getPixelAvailableBitSize() : 0;
    }
    
    /**
     * @brief 获取每行字节数（stride）
     */
    uint32_t getStride() const {
        uint32_t bpp = (getPixelAvailableBitSize() + 7) / 8;
        if(bpp == 0) {
            // 根据格式推断
            OBFormat fmt = getFormat();
            if(fmt == OB_FORMAT_Y8) bpp = 1;
            else if(fmt == OB_FORMAT_Y16 || fmt == OB_FORMAT_Z16) bpp = 2;
            else if(fmt == OB_FORMAT_RGB || fmt == OB_FORMAT_BGR) bpp = 3;
            else if(fmt == OB_FORMAT_RGBA || fmt == OB_FORMAT_BGRA) bpp = 4;
            else bpp = 2; // 默认
        }
        return getWidth() * bpp;
    }
};

/**
 * @brief 深度帧类
 */
class DepthFrame : public VideoFrame {
public:
    explicit DepthFrame(std::shared_ptr<ob::Frame> frame) : VideoFrame(frame) {}
    
    /**
     * @brief 获取深度值缩放因子
     * @return 深度值需要乘以该因子得到毫米单位的深度
     */
    float getValueScale() const {
        if(!obFrame_) return 1.0f;
        auto depthFrame = obFrame_->as<ob::DepthFrame>();
        return depthFrame ? depthFrame->getValueScale() : 1.0f;
    }
    
    /**
     * @brief 获取指定位置的深度值（毫米）
     * @param x 像素x坐标
     * @param y 像素y坐标
     * @return 深度值（毫米），如果无效返回0
     */
    float getDepthAt(uint32_t x, uint32_t y) const {
        if(!obFrame_ || x >= getWidth() || y >= getHeight()) return 0.0f;
        
        auto depthFrame = obFrame_->as<ob::DepthFrame>();
        if(!depthFrame) return 0.0f;
        
        const uint16_t* data = reinterpret_cast<const uint16_t*>(getData());
        uint32_t index = y * getWidth() + x;
        uint16_t rawValue = data[index];
        
        if(rawValue == 0) return 0.0f; // 无效深度
        
        return rawValue * getValueScale();
    }
    
    /**
     * @brief 获取原始深度数据指针
     */
    const uint16_t* getDepthData() const {
        return reinterpret_cast<const uint16_t*>(getData());
    }
};

/**
 * @brief 彩色帧类
 */
class ColorFrame : public VideoFrame {
public:
    explicit ColorFrame(std::shared_ptr<ob::Frame> frame) : VideoFrame(frame) {}
    
    /**
     * @brief 获取RGB数据指针
     */
    const uint8_t* getRGBData() const {
        return getData();
    }
    
    /**
     * @brief 检查是否为MJPEG格式
     */
    bool isMJPEG() const {
        return getFormat() == OB_FORMAT_MJPG;
    }
};

/**
 * @brief 红外帧类
 */
class IRFrame : public VideoFrame {
public:
    explicit IRFrame(std::shared_ptr<ob::Frame> frame) : VideoFrame(frame) {}
    
    /**
     * @brief 获取红外数据指针
     */
    const uint8_t* getIRData() const {
        return getData();
    }
};

/**
 * @brief 加速度计帧类
 */
class AccelFrame : public Frame {
public:
    explicit AccelFrame(std::shared_ptr<ob::Frame> frame) : Frame(frame) {}
    
    /**
     * @brief 获取加速度值
     */
    OBAccelValue getValue() const {
        if(!obFrame_) return OBAccelValue{0, 0, 0};
        auto accelFrame = obFrame_->as<ob::AccelFrame>();
        return accelFrame ? accelFrame->getValue() : OBAccelValue{0, 0, 0};
    }
    
    /**
     * @brief 获取温度
     */
    float getTemperature() const {
        if(!obFrame_) return 0.0f;
        auto accelFrame = obFrame_->as<ob::AccelFrame>();
        return accelFrame ? accelFrame->getTemperature() : 0.0f;
    }
};

/**
 * @brief 陀螺仪帧类
 */
class GyroFrame : public Frame {
public:
    explicit GyroFrame(std::shared_ptr<ob::Frame> frame) : Frame(frame) {}
    
    /**
     * @brief 获取陀螺仪值
     */
    OBGyroValue getValue() const {
        if(!obFrame_) return OBGyroValue{0, 0, 0};
        auto gyroFrame = obFrame_->as<ob::GyroFrame>();
        return gyroFrame ? gyroFrame->getValue() : OBGyroValue{0, 0, 0};
    }
    
    /**
     * @brief 获取温度
     */
    float getTemperature() const {
        if(!obFrame_) return 0.0f;
        auto gyroFrame = obFrame_->as<ob::GyroFrame>();
        return gyroFrame ? gyroFrame->getTemperature() : 0.0f;
    }
};

/**
 * @brief 帧集合类
 */
class FrameSet : public Frame {
public:
    explicit FrameSet(std::shared_ptr<ob::Frame> frame) : Frame(frame) {}
    
    /**
     * @brief 获取帧数量
     */
    uint32_t getCount() const {
        if(!obFrame_) return 0;
        auto frameSet = obFrame_->as<ob::FrameSet>();
        return frameSet ? frameSet->getCount() : 0;
    }
    
    /**
     * @brief 获取深度帧
     */
    DepthFramePtr getDepthFrame() const {
        if(!obFrame_) return nullptr;
        auto frameSet = obFrame_->as<ob::FrameSet>();
        if(!frameSet) return nullptr;
        
        auto depth = frameSet->getDepthFrame();
        if(!depth) return nullptr;
        
        return std::make_shared<DepthFrame>(depth);
    }
    
    /**
     * @brief 获取彩色帧
     */
    ColorFramePtr getColorFrame() const {
        if(!obFrame_) return nullptr;
        auto frameSet = obFrame_->as<ob::FrameSet>();
        if(!frameSet) return nullptr;
        
        auto color = frameSet->getColorFrame();
        if(!color) return nullptr;
        
        return std::make_shared<ColorFrame>(color);
    }
    
    /**
     * @brief 获取红外帧
     */
    IRFramePtr getIRFrame() const {
        if(!obFrame_) return nullptr;
        auto frameSet = obFrame_->as<ob::FrameSet>();
        if(!frameSet) return nullptr;
        
        auto ir = frameSet->getFrame(OB_FRAME_IR);
        if(!ir) ir = frameSet->getIrFrame();
        if(!ir) return nullptr;
        
        return std::make_shared<IRFrame>(ir);
    }
    
    /**
     * @brief 获取左红外帧
     */
    IRFramePtr getIRLeftFrame() const {
        if(!obFrame_) return nullptr;
        auto frameSet = obFrame_->as<ob::FrameSet>();
        if(!frameSet) return nullptr;
        
        auto ir = frameSet->getFrame(OB_FRAME_IR_LEFT);
        if(!ir) return nullptr;
        
        return std::make_shared<IRFrame>(ir);
    }
    
    /**
     * @brief 获取右红外帧
     */
    IRFramePtr getIRRightFrame() const {
        if(!obFrame_) return nullptr;
        auto frameSet = obFrame_->as<ob::FrameSet>();
        if(!frameSet) return nullptr;
        
        auto ir = frameSet->getFrame(OB_FRAME_IR_RIGHT);
        if(!ir) return nullptr;
        
        return std::make_shared<IRFrame>(ir);
    }
    
    /**
     * @brief 获取加速度帧
     */
    std::shared_ptr<AccelFrame> getAccelFrame() const {
        if(!obFrame_) return nullptr;
        auto frameSet = obFrame_->as<ob::FrameSet>();
        if(!frameSet) return nullptr;
        
        auto accel = frameSet->getFrame(OB_FRAME_ACCEL);
        if(!accel) accel = frameSet->getAccelFrame();
        if(!accel) return nullptr;
        
        return std::make_shared<AccelFrame>(accel);
    }
    
    /**
     * @brief 获取陀螺仪帧
     */
    std::shared_ptr<GyroFrame> getGyroFrame() const {
        if(!obFrame_) return nullptr;
        auto frameSet = obFrame_->as<ob::FrameSet>();
        if(!frameSet) return nullptr;
        
        auto gyro = frameSet->getFrame(OB_FRAME_GYRO);
        if(!gyro) gyro = frameSet->getGyroFrame();
        if(!gyro) return nullptr;
        
        return std::make_shared<GyroFrame>(gyro);
    }
    
    /**
     * @brief 检查是否包含指定类型帧
     */
    bool hasFrame(OBFrameType type) const {
        if(!obFrame_) return false;
        auto frameSet = obFrame_->as<ob::FrameSet>();
        if(!frameSet) return false;
        
        auto frame = frameSet->getFrame(type);
        return frame != nullptr;
    }
    
    /**
     * @brief 获取IMU数据（加速度+陀螺仪）
     */
    bool getIMUData(IMUData& data) const {
        auto accelFrame = getAccelFrame();
        auto gyroFrame = getGyroFrame();
        
        if(!accelFrame && !gyroFrame) return false;
        
        if(accelFrame) {
            auto val = accelFrame->getValue();
            data.accelX = val.x;
            data.accelY = val.y;
            data.accelZ = val.z;
            data.temperature = accelFrame->getTemperature();
            data.timestampUs = accelFrame->getTimestampUs();
        }
        
        if(gyroFrame) {
            auto val = gyroFrame->getValue();
            data.gyroX = val.x;
            data.gyroY = val.y;
            data.gyroZ = val.z;
            if(accelFrame == nullptr) {
                data.temperature = gyroFrame->getTemperature();
                data.timestampUs = gyroFrame->getTimestampUs();
            }
        }
        
        return true;
    }
};

/**
 * @brief 工具函数：创建帧对象
 */
inline FramePtr createFrame(std::shared_ptr<ob::Frame> obFrame) {
    if(!obFrame) return nullptr;
    
    OBFrameType type = obFrame->getType();
    
    switch(type) {
        case OB_FRAME_DEPTH:
            return std::make_shared<DepthFrame>(obFrame);
        case OB_FRAME_COLOR:
            return std::make_shared<ColorFrame>(obFrame);
        case OB_FRAME_IR:
        case OB_FRAME_IR_LEFT:
        case OB_FRAME_IR_RIGHT:
            return std::make_shared<IRFrame>(obFrame);
        case OB_FRAME_ACCEL:
            return std::make_shared<AccelFrame>(obFrame);
        case OB_FRAME_GYRO:
            return std::make_shared<GyroFrame>(obFrame);
        case OB_FRAME_SET:
            return std::make_shared<FrameSet>(obFrame);
        default:
            return std::make_shared<Frame>(obFrame);
    }
}

} // namespace ob_allinone
