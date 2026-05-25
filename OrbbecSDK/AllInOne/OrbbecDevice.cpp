// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

#include "OrbbecDevice.h"
#include <algorithm>

namespace ob_allinone {

OrbbecDevice::OrbbecDevice(std::shared_ptr<ob::Device> device) : device_(device) {
    if(device_) {
        auto devInfo = device_->getDeviceInfo();
        if(devInfo) {
            info_.name = devInfo->getName() ? devInfo->getName() : "";
            info_.serialNumber = devInfo->getSerialNumber() ? devInfo->getSerialNumber() : "";
            info_.firmwareVersion = devInfo->getFirmwareVersion() ? devInfo->getFirmwareVersion() : "";
            info_.connectionType = devInfo->getConnectionType() ? devInfo->getConnectionType() : "";
            info_.ipAddress = devInfo->getIpAddress() ? devInfo->getIpAddress() : "";
            info_.pid = devInfo->getPid();
            info_.vid = devInfo->getVid();
            info_.uid = devInfo->getUid() ? devInfo->getUid() : "";
        }
    }
}

std::vector<OBSensorType> OrbbecDevice::getSupportedSensors() const {
    std::vector<OBSensorType> sensors;
    if(!device_) return sensors;
    
    auto sensorList = device_->getSensorList();
    if(!sensorList) return sensors;
    
    uint32_t count = sensorList->getCount();
    for(uint32_t i = 0; i < count; i++) {
        sensors.push_back(sensorList->getSensorType(i));
    }
    
    return sensors;
}

bool OrbbecDevice::hasSensor(OBSensorType type) const {
    auto sensors = getSupportedSensors();
    return std::find(sensors.begin(), sensors.end(), type) != sensors.end();
}

std::vector<StreamProfileInfo> OrbbecDevice::getStreamProfileList(OBSensorType sensorType) const {
    std::vector<StreamProfileInfo> profiles;
    if(!device_) return profiles;
    
    try {
        auto sensor = device_->getSensor(sensorType);
        if(!sensor) return profiles;
        
        auto profileList = sensor->getStreamProfileList();
        if(!profileList) return profiles;
        
        uint32_t count = profileList->getCount();
        for(uint32_t i = 0; i < count; i++) {
            auto profile = profileList->getProfile(i);
            if(!profile) continue;
            
            auto videoProfile = profile->as<ob::VideoStreamProfile>();
            if(videoProfile) {
                StreamProfileInfo info;
                info.width = videoProfile->getWidth();
                info.height = videoProfile->getHeight();
                info.fps = videoProfile->getFps();
                info.format = videoProfile->getFormat();
                info.formatStr = formatToString(info.format);
                profiles.push_back(info);
            }
        }
    }
    catch(...) {
        // 传感器可能不存在
    }
    
    return profiles;
}

void OrbbecDevice::setIntProperty(OBPropertyID propertyId, int32_t value) {
    if(device_) {
        device_->setIntProperty(propertyId, value);
    }
}

int32_t OrbbecDevice::getIntProperty(OBPropertyID propertyId) const {
    if(!device_) return 0;
    return device_->getIntProperty(propertyId);
}

void OrbbecDevice::setFloatProperty(OBPropertyID propertyId, float value) {
    if(device_) {
        device_->setFloatProperty(propertyId, value);
    }
}

float OrbbecDevice::getFloatProperty(OBPropertyID propertyId) const {
    if(!device_) return 0.0f;
    return device_->getFloatProperty(propertyId);
}

void OrbbecDevice::setBoolProperty(OBPropertyID propertyId, bool value) {
    if(device_) {
        device_->setBoolProperty(propertyId, value);
    }
}

bool OrbbecDevice::getBoolProperty(OBPropertyID propertyId) const {
    if(!device_) return false;
    return device_->getBoolProperty(propertyId);
}

bool OrbbecDevice::isPropertySupported(OBPropertyID propertyId, OBPermissionType permission) const {
    if(!device_) return false;
    return device_->isPropertySupported(propertyId, permission);
}

OBIntPropertyRange OrbbecDevice::getIntPropertyRange(OBPropertyID propertyId) const {
    if(!device_) {
        return OBIntPropertyRange{0, 0, 0, 0};
    }
    return device_->getIntPropertyRange(propertyId);
}

OBFloatPropertyRange OrbbecDevice::getFloatPropertyRange(OBPropertyID propertyId) const {
    if(!device_) {
        return OBFloatPropertyRange{0.0f, 0.0f, 0.0f, 0.0f};
    }
    return device_->getFloatPropertyRange(propertyId);
}

void OrbbecDevice::setLaserPower(int power) {
    if(isPropertySupported(OB_PROP_LASER_POWER_INT, OB_PERMISSION_WRITE)) {
        setIntProperty(OB_PROP_LASER_POWER_INT, power);
    }
}

int OrbbecDevice::getLaserPower() const {
    if(isPropertySupported(OB_PROP_LASER_POWER_INT, OB_PERMISSION_READ)) {
        return getIntProperty(OB_PROP_LASER_POWER_INT);
    }
    return 0;
}

void OrbbecDevice::setExposure(int exposure) {
    if(isPropertySupported(OB_PROP_COLOR_EXPOSURE_INT, OB_PERMISSION_WRITE)) {
        setIntProperty(OB_PROP_COLOR_EXPOSURE_INT, exposure);
    }
    else if(isPropertySupported(OB_PROP_DEPTH_EXPOSURE_INT, OB_PERMISSION_WRITE)) {
        setIntProperty(OB_PROP_DEPTH_EXPOSURE_INT, exposure);
    }
}

int OrbbecDevice::getExposure() const {
    if(isPropertySupported(OB_PROP_COLOR_EXPOSURE_INT, OB_PERMISSION_READ)) {
        return getIntProperty(OB_PROP_COLOR_EXPOSURE_INT);
    }
    else if(isPropertySupported(OB_PROP_DEPTH_EXPOSURE_INT, OB_PERMISSION_READ)) {
        return getIntProperty(OB_PROP_DEPTH_EXPOSURE_INT);
    }
    return 0;
}

void OrbbecDevice::setGain(int gain) {
    if(isPropertySupported(OB_PROP_COLOR_GAIN_INT, OB_PERMISSION_WRITE)) {
        setIntProperty(OB_PROP_COLOR_GAIN_INT, gain);
    }
    else if(isPropertySupported(OB_PROP_DEPTH_GAIN_INT, OB_PERMISSION_WRITE)) {
        setIntProperty(OB_PROP_DEPTH_GAIN_INT, gain);
    }
}

int OrbbecDevice::getGain() const {
    if(isPropertySupported(OB_PROP_COLOR_GAIN_INT, OB_PERMISSION_READ)) {
        return getIntProperty(OB_PROP_COLOR_GAIN_INT);
    }
    else if(isPropertySupported(OB_PROP_DEPTH_GAIN_INT, OB_PERMISSION_READ)) {
        return getIntProperty(OB_PROP_DEPTH_GAIN_INT);
    }
    return 0;
}

void OrbbecDevice::setWhiteBalance(int wb) {
    if(isPropertySupported(OB_PROP_COLOR_WHITE_BALANCE_INT, OB_PERMISSION_WRITE)) {
        setIntProperty(OB_PROP_COLOR_WHITE_BALANCE_INT, wb);
    }
}

int OrbbecDevice::getWhiteBalance() const {
    if(isPropertySupported(OB_PROP_COLOR_WHITE_BALANCE_INT, OB_PERMISSION_READ)) {
        return getIntProperty(OB_PROP_COLOR_WHITE_BALANCE_INT);
    }
    return 0;
}

void OrbbecDevice::setAutoExposure(bool enable) {
    if(isPropertySupported(OB_PROP_COLOR_AUTO_EXPOSURE_BOOL, OB_PERMISSION_WRITE)) {
        setBoolProperty(OB_PROP_COLOR_AUTO_EXPOSURE_BOOL, enable);
    }
    else if(isPropertySupported(OB_PROP_DEPTH_AUTO_EXPOSURE_BOOL, OB_PERMISSION_WRITE)) {
        setBoolProperty(OB_PROP_DEPTH_AUTO_EXPOSURE_BOOL, enable);
    }
}

bool OrbbecDevice::getAutoExposure() const {
    if(isPropertySupported(OB_PROP_COLOR_AUTO_EXPOSURE_BOOL, OB_PERMISSION_READ)) {
        return getBoolProperty(OB_PROP_COLOR_AUTO_EXPOSURE_BOOL);
    }
    else if(isPropertySupported(OB_PROP_DEPTH_AUTO_EXPOSURE_BOOL, OB_PERMISSION_READ)) {
        return getBoolProperty(OB_PROP_DEPTH_AUTO_EXPOSURE_BOOL);
    }
    return false;
}

void OrbbecDevice::setAutoWhiteBalance(bool enable) {
    if(isPropertySupported(OB_PROP_COLOR_AUTO_WHITE_BALANCE_BOOL, OB_PERMISSION_WRITE)) {
        setBoolProperty(OB_PROP_COLOR_AUTO_WHITE_BALANCE_BOOL, enable);
    }
}

bool OrbbecDevice::getAutoWhiteBalance() const {
    if(isPropertySupported(OB_PROP_COLOR_AUTO_WHITE_BALANCE_BOOL, OB_PERMISSION_READ)) {
        return getBoolProperty(OB_PROP_COLOR_AUTO_WHITE_BALANCE_BOOL);
    }
    return false;
}

void OrbbecDevice::setMirror(bool enable) {
    if(isPropertySupported(OB_PROP_DEPTH_MIRROR_BOOL, OB_PERMISSION_WRITE)) {
        setBoolProperty(OB_PROP_DEPTH_MIRROR_BOOL, enable);
    }
    if(isPropertySupported(OB_PROP_COLOR_MIRROR_BOOL, OB_PERMISSION_WRITE)) {
        setBoolProperty(OB_PROP_COLOR_MIRROR_BOOL, enable);
    }
}

bool OrbbecDevice::getMirror() const {
    if(isPropertySupported(OB_PROP_DEPTH_MIRROR_BOOL, OB_PERMISSION_READ)) {
        return getBoolProperty(OB_PROP_DEPTH_MIRROR_BOOL);
    }
    return false;
}

void OrbbecDevice::setHardwareD2C(bool enable) {
    if(isPropertySupported(OB_PROP_DEPTH_ALIGN_HARDWARE_BOOL, OB_PERMISSION_WRITE)) {
        setBoolProperty(OB_PROP_DEPTH_ALIGN_HARDWARE_BOOL, enable);
    }
}

bool OrbbecDevice::getHardwareD2C() const {
    if(isPropertySupported(OB_PROP_DEPTH_ALIGN_HARDWARE_BOOL, OB_PERMISSION_READ)) {
        return getBoolProperty(OB_PROP_DEPTH_ALIGN_HARDWARE_BOOL);
    }
    return false;
}

void OrbbecDevice::setSoftwareFilter(bool enable) {
    if(isPropertySupported(OB_PROP_DEPTH_SOFT_FILTER_BOOL, OB_PERMISSION_WRITE)) {
        setBoolProperty(OB_PROP_DEPTH_SOFT_FILTER_BOOL, enable);
    }
}

bool OrbbecDevice::getSoftwareFilter() const {
    if(isPropertySupported(OB_PROP_DEPTH_SOFT_FILTER_BOOL, OB_PERMISSION_READ)) {
        return getBoolProperty(OB_PROP_DEPTH_SOFT_FILTER_BOOL);
    }
    return false;
}

void OrbbecDevice::enableGlobalTimestamp(bool enable) {
    if(device_ && isGlobalTimestampSupported()) {
        device_->enableGlobalTimestamp(enable);
    }
}

bool OrbbecDevice::isGlobalTimestampSupported() const {
    if(!device_) return false;
    return device_->isGlobalTimestampSupported();
}

void OrbbecDevice::setDeviceStateCallback(DeviceStateCallback callback) {
    if(!device_) return;
    
    device_->setDeviceStateChangedCallback(
        [callback](OBDeviceState state, const char* message) {
            if(callback) {
                callback(state, message ? message : "");
            }
        }
    );
}

std::string OrbbecDevice::getCurrentDepthWorkMode() const {
    if(!device_) return "";
    
    try {
        auto mode = device_->getCurrentDepthWorkMode();
        return std::string(mode.name);
    }
    catch(...) {
        return "";
    }
}

std::vector<std::string> OrbbecDevice::getDepthWorkModeList() const {
    std::vector<std::string> modes;
    if(!device_) return modes;
    
    try {
        auto modeList = device_->getDepthWorkModeList();
        if(modeList) {
            uint32_t count = modeList->getCount();
            for(uint32_t i = 0; i < count; i++) {
                auto mode = modeList->getName(i);
                if(mode) {
                    modes.emplace_back(mode);
                }
            }
        }
    }
    catch(...) {
        // 可能不支持
    }
    
    return modes;
}

void OrbbecDevice::switchDepthWorkMode(const std::string& modeName) {
    if(device_) {
        device_->switchDepthWorkMode(modeName.c_str());
    }
}

void OrbbecDevice::reboot() {
    if(device_) {
        device_->reboot();
    }
}

void OrbbecDevice::reboot(uint32_t delayMs) {
    if(device_) {
        device_->reboot(delayMs);
    }
}

void OrbbecDevice::enableHeartbeat(bool enable) {
    if(device_) {
        device_->enableHeartbeat(enable);
    }
}

std::string OrbbecDevice::getCurrentPreset() const {
    if(!device_) return "";
    
    try {
        return std::string(device_->getCurrentPresetName());
    }
    catch(...) {
        return "";
    }
}

void OrbbecDevice::loadPreset(const std::string& presetName) {
    if(device_) {
        device_->loadPreset(presetName.c_str());
    }
}

std::vector<std::string> OrbbecDevice::getAvailablePresets() const {
    std::vector<std::string> presets;
    if(!device_) return presets;
    
    try {
        auto presetList = device_->getAvailablePresetList();
        if(presetList) {
            uint32_t count = presetList->getCount();
            for(uint32_t i = 0; i < count; i++) {
                presets.emplace_back(presetList->getName(i));
            }
        }
    }
    catch(...) {
        // 可能不支持
    }
    
    return presets;
}

void OrbbecDevice::loadPresetFromJsonFile(const std::string& filePath) {
    if(device_) {
        device_->loadPresetFromJsonFile(filePath.c_str());
    }
}

void OrbbecDevice::exportSettingsAsPresetJsonFile(const std::string& filePath) const {
    if(device_) {
        device_->exportSettingsAsPresetJsonFile(filePath.c_str());
    }
}

CameraParameters OrbbecDevice::getCameraParameters() const {
    CameraParameters params;
    // 需要通过Pipeline获取
    return params;
}

CameraParameters OrbbecDevice::getCameraParameters(uint32_t colorWidth, uint32_t colorHeight,
                                                    uint32_t depthWidth, uint32_t depthHeight) const {
    CameraParameters params;
    // 需要通过Pipeline获取
    (void)colorWidth; (void)colorHeight; (void)depthWidth; (void)depthHeight;
    return params;
}

OBCalibrationParam OrbbecDevice::getCalibrationParam(std::shared_ptr<ob::Config> config) {
    if(!device_) return OBCalibrationParam{};
    // 需要通过Pipeline获取
    (void)config;
    return OBCalibrationParam{};
}

std::vector<uint8_t> OrbbecDevice::sendAndReceiveData(const std::vector<uint8_t>& sendData) {
    std::vector<uint8_t> receiveData(1024);
    uint32_t receiveSize = 1024;
    
    if(device_) {
        device_->sendAndReceiveData(sendData.data(), static_cast<uint32_t>(sendData.size()),
                                     receiveData.data(), &receiveSize);
        receiveData.resize(receiveSize);
    }
    
    return receiveData;
}

void OrbbecDevice::updateFirmware(const std::string& filePath,
                                   std::function<void(OBFwUpdateState, const char*, uint8_t)> callback,
                                   bool async) {
    if(device_) {
        device_->updateFirmware(filePath.c_str(),
            [callback](OBFwUpdateState state, const char* message, uint8_t percent) {
                if(callback) {
                    callback(state, message, percent);
                }
            }, async);
    }
}

} // namespace ob_allinone
