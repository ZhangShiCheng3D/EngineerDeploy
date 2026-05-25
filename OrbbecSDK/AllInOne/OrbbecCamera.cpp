// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

#include "OrbbecCamera.h"
#include "OrbbecCameraManager.h"
#include <iostream>

namespace ob_allinone {

OrbbecCamera::OrbbecCamera() {
    try {
        pipeline_ = std::make_unique<ob::Pipeline>();
        auto obDevice = pipeline_->getDevice();
        if(obDevice) {
            device_ = std::make_shared<OrbbecDevice>(obDevice);
            isInitialized_ = true;
        }
        createDefaultConfig();
    }
    catch(const ob::Error& e) {
        std::cerr << "Failed to initialize camera: " << e.what() << std::endl;
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

OrbbecCamera::OrbbecCamera(OrbbecDevicePtr device) : device_(device) {
    if(!device_ || !device_->isValid()) {
        throw OrbbecException("Invalid device", "OrbbecCamera", OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    try {
        pipeline_ = std::make_unique<ob::Pipeline>(device_->getObDevice());
        isInitialized_ = true;
        createDefaultConfig();
    }
    catch(const ob::Error& e) {
        std::cerr << "Failed to initialize camera with device: " << e.what() << std::endl;
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

OrbbecCamera::~OrbbecCamera() {
    try {
        stop();
    }
    catch(...) {
        // 析构函数不抛异常
    }
}

//=========================================================================
// 静态工厂方法实现
//=========================================================================

std::shared_ptr<OrbbecCamera> OrbbecCamera::create() {
    try {
        return std::make_shared<OrbbecCamera>();
    }
    catch(...) {
        return nullptr;
    }
}

std::shared_ptr<OrbbecCamera> OrbbecCamera::createRGBD() {
    auto camera = create();
    if(camera) {
        camera->setupForRGBD();
    }
    return camera;
}

std::shared_ptr<OrbbecCamera> OrbbecCamera::createDepthOnly(uint32_t width, 
                                                             uint32_t height, 
                                                             uint32_t fps) {
    auto camera = create();
    if(camera) {
        camera->setupForDepthOnly(width, height, fps);
    }
    return camera;
}

std::shared_ptr<OrbbecCamera> OrbbecCamera::createColorOnly(uint32_t width,
                                                             uint32_t height,
                                                             uint32_t fps) {
    auto camera = create();
    if(camera) {
        camera->setupForColorOnly(width, height, fps);
    }
    return camera;
}

std::shared_ptr<OrbbecCamera> OrbbecCamera::createFromIndex(uint32_t index) {
    try {
        OrbbecCameraManager manager;
        auto device = manager.createDevice(index);
        if(!device) {
            return nullptr;
        }
        return std::make_shared<OrbbecCamera>(device);
    }
    catch(...) {
        return nullptr;
    }
}

std::shared_ptr<OrbbecCamera> OrbbecCamera::createFromSerialNumber(const std::string& serialNumber) {
    try {
        OrbbecCameraManager manager;
        int index = manager.findDeviceBySerialNumber(serialNumber);
        if(index < 0) {
            return nullptr;
        }
        auto device = manager.createDevice(static_cast<uint32_t>(index));
        if(!device) {
            return nullptr;
        }
        return std::make_shared<OrbbecCamera>(device);
    }
    catch(...) {
        return nullptr;
    }
}

void OrbbecCamera::createDefaultConfig() {
    config_ = std::make_shared<ob::Config>();
}

OrbbecDevicePtr OrbbecCamera::getDevice() const {
    return device_;
}

bool OrbbecCamera::isInitialized() const {
    return isInitialized_.load();
}

bool OrbbecCamera::isStreaming() const {
    return isStreaming_.load();
}

void OrbbecCamera::enableDepthStream(uint32_t width, uint32_t height, 
                                      uint32_t fps, OBFormat format) {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "enableDepthStream", 
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(!config_) {
        createDefaultConfig();
    }
    
    try {
        if(width == 0 && height == 0 && fps == 0 && format == OB_FORMAT_ANY) {
            // 使用默认配置
            config_->enableStream(OB_SENSOR_DEPTH);
        }
        else {
            config_->enableVideoStream(OB_SENSOR_DEPTH, width, height, fps, format);
        }
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::enableColorStream(uint32_t width, uint32_t height,
                                      uint32_t fps, OBFormat format) {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "enableColorStream",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(!config_) {
        createDefaultConfig();
    }
    
    try {
        if(width == 0 && height == 0 && fps == 0 && format == OB_FORMAT_ANY) {
            config_->enableStream(OB_SENSOR_COLOR);
        }
        else {
            config_->enableVideoStream(OB_SENSOR_COLOR, width, height, fps, format);
        }
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::enableIRStream(uint32_t width, uint32_t height,
                                   uint32_t fps, OBFormat format) {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "enableIRStream",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(!config_) {
        createDefaultConfig();
    }
    
    try {
        if(width == 0 && height == 0 && fps == 0 && format == OB_FORMAT_ANY) {
            config_->enableStream(OB_SENSOR_IR);
        }
        else {
            config_->enableVideoStream(OB_SENSOR_IR, width, height, fps, format);
        }
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::enableIRLeftStream(uint32_t width, uint32_t height,
                                       uint32_t fps, OBFormat format) {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "enableIRLeftStream",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(!config_) {
        createDefaultConfig();
    }
    
    try {
        if(width == 0 && height == 0 && fps == 0 && format == OB_FORMAT_ANY) {
            config_->enableStream(OB_SENSOR_IR_LEFT);
        }
        else {
            config_->enableVideoStream(OB_SENSOR_IR_LEFT, width, height, fps, format);
        }
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::enableIRRightStream(uint32_t width, uint32_t height,
                                        uint32_t fps, OBFormat format) {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "enableIRRightStream",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(!config_) {
        createDefaultConfig();
    }
    
    try {
        if(width == 0 && height == 0 && fps == 0 && format == OB_FORMAT_ANY) {
            config_->enableStream(OB_SENSOR_IR_RIGHT);
        }
        else {
            config_->enableVideoStream(OB_SENSOR_IR_RIGHT, width, height, fps, format);
        }
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::enableAccelStream(OBAccelFullScaleRange fullScaleRange,
                                      OBAccelSampleRate sampleRate) {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "enableAccelStream",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(!config_) {
        createDefaultConfig();
    }
    
    try {
        config_->enableAccelStream(fullScaleRange, sampleRate);
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::enableGyroStream(OBGyroFullScaleRange fullScaleRange,
                                     OBGyroSampleRate sampleRate) {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "enableGyroStream",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(!config_) {
        createDefaultConfig();
    }
    
    try {
        config_->enableGyroStream(fullScaleRange, sampleRate);
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::enableAllStreams() {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "enableAllStreams",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(!config_) {
        createDefaultConfig();
    }
    
    try {
        config_->enableAllStream();
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::disableStream(OBStreamType streamType) {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "disableStream",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(config_) {
        try {
            config_->disableStream(streamType);
        }
        catch(const ob::Error& e) {
            throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
        }
    }
}

void OrbbecCamera::disableAllStreams() {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "disableAllStreams",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    if(config_) {
        try {
            config_->disableAllStream();
        }
        catch(const ob::Error& e) {
            throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
        }
    }
}

std::vector<OBStreamType> OrbbecCamera::getEnabledStreams() const {
    std::vector<OBStreamType> streams;
    
    if(config_) {
        try {
            auto profileList = config_->getEnabledStreamProfileList();
            if(profileList) {
                uint32_t count = profileList->getCount();
                for(uint32_t i = 0; i < count; i++) {
                    auto profile = profileList->getProfile(i);
                    if(profile) {
                        streams.push_back(profile->getStreamType());
                    }
                }
            }
        }
        catch(...) {
            // 忽略错误
        }
    }
    
    return streams;
}

void OrbbecCamera::setAlignMode(AlignMode mode) {
    if(isStreaming_) {
        throw OrbbecException("Cannot configure while streaming", "setAlignMode",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    alignMode_ = mode;
    
    if(config_) {
        OBAlignMode obMode;
        switch(mode) {
            case AlignMode::D2C:
                obMode = ALIGN_D2C_SW_MODE;
                break;
            case AlignMode::C2D:
                obMode = ALIGN_C2D_SW_MODE;
                break;
            case AlignMode::HARDWARE_D2C:
                obMode = ALIGN_D2C_HW_MODE;
                break;
            case AlignMode::HARDWARE_C2D:
                obMode = ALIGN_C2D_HW_MODE;
                break;
            default:
                obMode = ALIGN_DISABLE;
                break;
        }
        
        try {
            config_->setAlignMode(obMode);
        }
        catch(const ob::Error& e) {
            throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
        }
    }
}

AlignMode OrbbecCamera::getAlignMode() const {
    return alignMode_;
}

void OrbbecCamera::setDepthScaleAfterAlign(bool enable) {
    if(config_) {
        try {
            config_->setDepthScaleRequire(enable);
        }
        catch(const ob::Error& e) {
            throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
        }
    }
}

void OrbbecCamera::enableFrameSync() {
    if(pipeline_ && isStreaming_) {
        try {
            pipeline_->enableFrameSync();
        }
        catch(const ob::Error& e) {
            throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
        }
    }
}

void OrbbecCamera::disableFrameSync() {
    if(pipeline_ && isStreaming_) {
        try {
            pipeline_->disableFrameSync();
        }
        catch(const ob::Error& e) {
            throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
        }
    }
}

void OrbbecCamera::setFrameAggregateOutputMode(OBFrameAggregateOutputMode mode) {
    if(config_) {
        try {
            config_->setFrameAggregateOutputMode(mode);
        }
        catch(const ob::Error& e) {
            throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
        }
    }
}

void OrbbecCamera::start() {
    if(isStreaming_) {
        return; // 已经在运行
    }
    
    if(!pipeline_) {
        throw OrbbecException("Pipeline not initialized", "start", 
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    try {
        pipeline_->start(config_);
        isStreaming_ = true;
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::start(FrameSetCallback callback) {
    if(isStreaming_) {
        return;
    }
    
    if(!pipeline_) {
        throw OrbbecException("Pipeline not initialized", "start",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    
    try {
        framesetCallback_ = callback;
        
        pipeline_->start(config_, [this](std::shared_ptr<ob::FrameSet> frameSet) {
            if(frameSet) {
                onFramesetReceived(frameSet);
            }
        });
        
        isStreaming_ = true;
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::stop() {
    if(!isStreaming_ || !pipeline_) {
        return;
    }
    
    try {
        pipeline_->stop();
        isStreaming_ = false;
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCamera::restart() {
    stop();
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    start();
}

FrameSetPtr OrbbecCamera::waitForFrames(uint32_t timeoutMs) {
    if(!isStreaming_ || !pipeline_) {
        return nullptr;
    }
    
    try {
        auto obFrameSet = pipeline_->waitForFrameset(timeoutMs);
        if(obFrameSet) {
            return std::make_shared<FrameSet>(obFrameSet);
        }
    }
    catch(const ob::Error& e) {
        // 超时或其他错误
    }
    
    return nullptr;
}

DepthFramePtr OrbbecCamera::waitForDepthFrame(uint32_t timeoutMs) {
    auto frameSet = waitForFrames(timeoutMs);
    if(frameSet) {
        return frameSet->getDepthFrame();
    }
    return nullptr;
}

ColorFramePtr OrbbecCamera::waitForColorFrame(uint32_t timeoutMs) {
    auto frameSet = waitForFrames(timeoutMs);
    if(frameSet) {
        return frameSet->getColorFrame();
    }
    return nullptr;
}

IRFramePtr OrbbecCamera::waitForIRFrame(uint32_t timeoutMs) {
    auto frameSet = waitForFrames(timeoutMs);
    if(frameSet) {
        return frameSet->getIRFrame();
    }
    return nullptr;
}

FrameSetPtr OrbbecCamera::tryGetFrames() {
    return waitForFrames(1); // 1ms 超时，近似非阻塞
}

void OrbbecCamera::setFramesetCallback(FrameSetCallback callback) {
    framesetCallback_ = callback;
}

void OrbbecCamera::setDepthFrameCallback(DepthFrameCallback callback) {
    depthCallback_ = callback;
}

void OrbbecCamera::setColorFrameCallback(ColorFrameCallback callback) {
    colorCallback_ = callback;
}

void OrbbecCamera::setIRFrameCallback(IRFrameCallback callback) {
    irCallback_ = callback;
}

void OrbbecCamera::clearCallbacks() {
    framesetCallback_ = nullptr;
    depthCallback_ = nullptr;
    colorCallback_ = nullptr;
    irCallback_ = nullptr;
}

void OrbbecCamera::onFramesetReceived(std::shared_ptr<ob::FrameSet> obFrameSet) {
    if(!obFrameSet) return;
    
    // 转换为封装类型
    auto frameSet = std::make_shared<FrameSet>(obFrameSet);
    
    // 调用帧集合回调
    if(framesetCallback_) {
        framesetCallback_(frameSet);
    }
    
    // 调用单独帧回调
    if(depthCallback_) {
        auto depthFrame = frameSet->getDepthFrame();
        if(depthFrame) {
            depthCallback_(depthFrame);
        }
    }
    
    if(colorCallback_) {
        auto colorFrame = frameSet->getColorFrame();
        if(colorFrame) {
            colorCallback_(colorFrame);
        }
    }
    
    if(irCallback_) {
        auto irFrame = frameSet->getIRFrame();
        if(irFrame) {
            irCallback_(irFrame);
        }
    }
}

CameraParameters OrbbecCamera::getCameraParameters() {
    CameraParameters params;
    if(!pipeline_) return params;
    
    try {
        params.params = pipeline_->getCameraParam();
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
    
    return params;
}

CameraParameters OrbbecCamera::getCameraParameters(uint32_t colorWidth, uint32_t colorHeight,
                                                    uint32_t depthWidth, uint32_t depthHeight) {
    CameraParameters params;
    if(!pipeline_) return params;
    
    try {
        params.params = pipeline_->getCameraParamWithProfile(colorWidth, colorHeight,
                                                              depthWidth, depthHeight);
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
    
    return params;
}

OBCalibrationParam OrbbecCamera::getCalibrationParam() {
    if(!pipeline_ || !config_) {
        return OBCalibrationParam{};
    }
    
    try {
        return pipeline_->getCalibrationParam(config_);
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

OBCameraIntrinsic OrbbecCamera::getDepthIntrinsic() {
    auto params = getCameraParameters();
    return params.params.depthIntrinsic;
}

OBCameraIntrinsic OrbbecCamera::getColorIntrinsic() {
    auto params = getCameraParameters();
    return params.params.rgbIntrinsic;
}

OBCameraExtrinsic OrbbecCamera::getDepthToColorExtrinsic() {
    auto params = getCameraParameters();
    return params.params.transform;
}

OBCameraExtrinsic OrbbecCamera::getColorToDepthExtrinsic() {
    auto params = getCameraParameters();
    return params.params.transform;
}

std::shared_ptr<ob::PointCloudFilter> OrbbecCamera::createPointCloudFilter() {
    if(!pointCloudFilter_) {
        pointCloudFilter_ = std::make_shared<ob::PointCloudFilter>();
        pointCloudFilter_->setCameraParam(getCameraParameters().params);
    }
    return pointCloudFilter_;
}

FramePtr OrbbecCamera::generatePointCloud(DepthFramePtr depthFrame, ColorFramePtr colorFrame) {
    if(!depthFrame || !depthFrame->isValid()) {
        return nullptr;
    }
    
    try {
        auto filter = createPointCloudFilter();
        
        std::shared_ptr<ob::Frame> obDepthFrame = depthFrame->getObFrame();
        std::shared_ptr<ob::Frame> obColorFrame = colorFrame ? colorFrame->getObFrame() : nullptr;
        
        std::shared_ptr<ob::Frame> pointCloud;
        if(obColorFrame) {
            pointCloud = filter->process(obDepthFrame, obColorFrame);
        }
        else {
            pointCloud = filter->process(obDepthFrame);
        }
        
        if(pointCloud) {
            return createFrame(pointCloud);
        }
    }
    catch(const ob::Error& e) {
        std::cerr << "Point cloud generation failed: " << e.what() << std::endl;
    }
    
    return nullptr;
}

FramePtr OrbbecCamera::generatePointCloud(FrameSetPtr frameSet) {
    if(!frameSet) return nullptr;
    
    auto depthFrame = frameSet->getDepthFrame();
    auto colorFrame = frameSet->getColorFrame();
    
    return generatePointCloud(depthFrame, colorFrame);
}

void OrbbecCamera::setupForRGBD() {
    disableAllStreams();
    enableDepthStream(640, 480, 30);
    enableColorStream(1280, 720, 30);
    setAlignMode(AlignMode::D2C);
}

void OrbbecCamera::setupForDepthOnly(uint32_t width, uint32_t height, uint32_t fps) {
    disableAllStreams();
    enableDepthStream(width, height, fps);
}

void OrbbecCamera::setupForColorOnly(uint32_t width, uint32_t height, uint32_t fps) {
    disableAllStreams();
    enableColorStream(width, height, fps);
}

void OrbbecCamera::setupForDepthIR(uint32_t width, uint32_t height, uint32_t fps) {
    disableAllStreams();
    enableDepthStream(width, height, fps);
    enableIRStream(width, height, fps);
}

void OrbbecCamera::setupForAllStreams() {
    disableAllStreams();
    enableAllStreams();
}

} // namespace ob_allinone
