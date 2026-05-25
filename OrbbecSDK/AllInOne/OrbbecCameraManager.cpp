// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

#include "OrbbecCameraManager.h"
#include <iostream>
#include <sstream>

namespace ob_allinone {

OrbbecCameraManager::OrbbecCameraManager(const std::string& configPath) {
    try {
        context_ = std::make_shared<ob::Context>(configPath.c_str());
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

OrbbecCameraManager::~OrbbecCameraManager() {
    // 清理资源
}

std::shared_ptr<ob::DeviceList> OrbbecCameraManager::queryDeviceList() const {
    if(!context_) return nullptr;
    
    try {
        return context_->queryDeviceList();
    }
    catch(...) {
        return nullptr;
    }
}

uint32_t OrbbecCameraManager::getDeviceCount() const {
    auto list = queryDeviceList();
    if(!list) return 0;
    
    try {
        return list->getCount();
    }
    catch(...) {
        return 0;
    }
}

std::vector<DeviceInfo> OrbbecCameraManager::listDevices() const {
    std::vector<DeviceInfo> devices;
    
    auto list = queryDeviceList();
    if(!list) return devices;
    
    try {
        uint32_t count = list->getCount();
        for(uint32_t i = 0; i < count; i++) {
            auto devInfo = list->getDeviceInfo(i);
            if(devInfo) {
                DeviceInfo info;
                info.name = devInfo->getName() ? devInfo->getName() : "";
                info.serialNumber = devInfo->getSerialNumber() ? devInfo->getSerialNumber() : "";
                info.firmwareVersion = devInfo->getFirmwareVersion() ? devInfo->getFirmwareVersion() : "";
                info.connectionType = devInfo->getConnectionType() ? devInfo->getConnectionType() : "";
                info.ipAddress = devInfo->getIpAddress() ? devInfo->getIpAddress() : "";
                info.pid = devInfo->getPid();
                info.vid = devInfo->getVid();
                info.uid = devInfo->getUid() ? devInfo->getUid() : "";
                devices.push_back(info);
            }
        }
    }
    catch(...) {
        // 忽略错误
    }
    
    return devices;
}

DeviceInfo OrbbecCameraManager::getDeviceInfo(uint32_t index) const {
    auto devices = listDevices();
    if(index >= devices.size()) {
        throw OrbbecException("Device index out of range", "getDeviceInfo",
                              OB_EXCEPTION_TYPE_INVALID_VALUE);
    }
    return devices[index];
}

int OrbbecCameraManager::findDeviceBySerialNumber(const std::string& serialNumber) const {
    auto devices = listDevices();
    for(size_t i = 0; i < devices.size(); i++) {
        if(devices[i].serialNumber == serialNumber) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int OrbbecCameraManager::findDeviceByUid(const std::string& uid) const {
    auto devices = listDevices();
    for(size_t i = 0; i < devices.size(); i++) {
        if(devices[i].uid == uid) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void OrbbecCameraManager::printDeviceList() const {
    auto devices = listDevices();
    
    std::cout << "========== Orbbec Devices ==========" << std::endl;
    std::cout << "Found " << devices.size() << " device(s)" << std::endl;
    std::cout << std::endl;
    
    for(size_t i = 0; i < devices.size(); i++) {
        std::cout << "[" << i << "] " << devices[i].name << std::endl;
        std::cout << "    Serial Number: " << devices[i].serialNumber << std::endl;
        std::cout << "    Firmware: " << devices[i].firmwareVersion << std::endl;
        std::cout << "    Connection: " << devices[i].connectionType;
        if(!devices[i].ipAddress.empty() && devices[i].ipAddress != "0.0.0.0") {
            std::cout << " (" << devices[i].ipAddress << ")";
        }
        std::cout << std::endl;
        std::cout << "    PID/VID: " << devices[i].pid << "/" << devices[i].vid << std::endl;
        std::cout << "    UID: " << devices[i].uid << std::endl;
        std::cout << std::endl;
    }
}

std::shared_ptr<OrbbecCamera> OrbbecCameraManager::openDevice(uint32_t index) {
    auto device = createDevice(index);
    if(!device) {
        return nullptr;
    }
    
    try {
        return std::make_shared<OrbbecCamera>(device);
    }
    catch(const OrbbecException& e) {
        std::cerr << "Failed to open device: " << e.what() << std::endl;
        return nullptr;
    }
}

std::shared_ptr<OrbbecCamera> OrbbecCameraManager::openFirstDevice() {
    if(getDeviceCount() == 0) {
        std::cerr << "No device found" << std::endl;
        return nullptr;
    }
    
    return openDevice(0);
}

std::shared_ptr<OrbbecCamera> OrbbecCameraManager::openDeviceBySerialNumber(
    const std::string& serialNumber) {
    int index = findDeviceBySerialNumber(serialNumber);
    if(index < 0) {
        std::cerr << "Device with serial number " << serialNumber << " not found" << std::endl;
        return nullptr;
    }
    
    return openDevice(static_cast<uint32_t>(index));
}

std::shared_ptr<OrbbecCamera> OrbbecCameraManager::openDeviceByUid(const std::string& uid) {
    int index = findDeviceByUid(uid);
    if(index < 0) {
        std::cerr << "Device with UID " << uid << " not found" << std::endl;
        return nullptr;
    }
    
    return openDevice(static_cast<uint32_t>(index));
}

std::vector<std::shared_ptr<OrbbecCamera>> OrbbecCameraManager::openAllDevices() {
    std::vector<std::shared_ptr<OrbbecCamera>> cameras;
    
    uint32_t count = getDeviceCount();
    for(uint32_t i = 0; i < count; i++) {
        auto camera = openDevice(i);
        if(camera) {
            cameras.push_back(camera);
        }
    }
    
    return cameras;
}

OrbbecDevicePtr OrbbecCameraManager::createDevice(uint32_t index) {
    auto list = queryDeviceList();
    if(!list) {
        return nullptr;
    }
    
    try {
        uint32_t count = list->getCount();
        if(index >= count) {
            std::cerr << "Device index " << index << " out of range (" << count << " devices)" 
                      << std::endl;
            return nullptr;
        }
        
        auto obDevice = list->getDevice(index);
        if(!obDevice) {
            return nullptr;
        }
        
        return std::make_shared<OrbbecDevice>(obDevice);
    }
    catch(const ob::Error& e) {
        std::cerr << "Failed to create device: " << e.what() << std::endl;
        return nullptr;
    }
}

OrbbecDevicePtr OrbbecCameraManager::createNetDevice(const std::string& ipAddress, 
                                                      uint16_t port) {
    if(!context_) return nullptr;
    
    try {
        auto obDevice = context_->createNetDevice(ipAddress.c_str(), port);
        if(!obDevice) {
            return nullptr;
        }
        
        return std::make_shared<OrbbecDevice>(obDevice);
    }
    catch(const ob::Error& e) {
        std::cerr << "Failed to create net device: " << e.what() << std::endl;
        return nullptr;
    }
}

void OrbbecCameraManager::setDeviceChangeCallback(DeviceChangeCallback callback) {
    deviceChangeCallback_ = callback;
    
    if(!context_) return;
    
    try {
        context_->setDeviceChangedCallback(
            [this](std::shared_ptr<ob::DeviceList> removed, 
                   std::shared_ptr<ob::DeviceList> added) {
                onDeviceChanged(removed, added);
            }
        );
    }
    catch(const ob::Error& e) {
        throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
    }
}

void OrbbecCameraManager::onDeviceChanged(std::shared_ptr<ob::DeviceList> removed,
                                           std::shared_ptr<ob::DeviceList> added) {
    if(!deviceChangeCallback_) return;
    
    // 处理移除的设备
    if(removed) {
        try {
            uint32_t count = removed->getCount();
            for(uint32_t i = 0; i < count; i++) {
                auto devInfo = removed->getDeviceInfo(i);
                if(devInfo) {
                    DeviceInfo info;
                    info.name = devInfo->getName() ? devInfo->getName() : "";
                    info.serialNumber = devInfo->getSerialNumber() ? devInfo->getSerialNumber() : "";
                    info.uid = devInfo->getUid() ? devInfo->getUid() : "";
                    deviceChangeCallback_(DeviceChangeType::REMOVED, info);
                }
            }
        }
        catch(...) {
            // 忽略错误
        }
    }
    
    // 处理添加的设备
    if(added) {
        try {
            uint32_t count = added->getCount();
            for(uint32_t i = 0; i < count; i++) {
                auto devInfo = added->getDeviceInfo(i);
                if(devInfo) {
                    DeviceInfo info;
                    info.name = devInfo->getName() ? devInfo->getName() : "";
                    info.serialNumber = devInfo->getSerialNumber() ? devInfo->getSerialNumber() : "";
                    info.uid = devInfo->getUid() ? devInfo->getUid() : "";
                    deviceChangeCallback_(DeviceChangeType::ADDED, info);
                }
            }
        }
        catch(...) {
            // 忽略错误
        }
    }
}

void OrbbecCameraManager::enableNetDeviceEnumeration(bool enable) {
    if(context_) {
        try {
            context_->enableNetDeviceEnumeration(enable);
        }
        catch(const ob::Error& e) {
            throw OrbbecException(e.what(), e.getFunction(), e.getExceptionType());
        }
    }
}

bool OrbbecCameraManager::forceIpConfig(const std::string& macAddress, 
                                         const OBNetIpConfig& config) {
    if(!context_) return false;
    
    try {
        return context_->forceIp(macAddress.c_str(), config);
    }
    catch(const ob::Error& e) {
        std::cerr << "Failed to force IP config: " << e.what() << std::endl;
        return false;
    }
}

void OrbbecCameraManager::setLogLevel(OBLogSeverity severity) {
    ob::Context::setLoggerSeverity(severity);
}

void OrbbecCameraManager::setLogToFile(OBLogSeverity severity, const std::string& directory) {
    ob::Context::setLoggerToFile(severity, directory.c_str());
}

void OrbbecCameraManager::setLogToConsole(OBLogSeverity severity) {
    ob::Context::setLoggerToConsole(severity);
}

void OrbbecCameraManager::setExtensionsDirectory(const std::string& directory) {
    ob::Context::setExtensionsDirectory(directory.c_str());
}

void OrbbecCameraManager::freeIdleMemory() const {
    if(context_) {
        try {
            context_->freeIdleMemory();
        }
        catch(...) {
            // 忽略错误
        }
    }
}

std::string OrbbecCameraManager::getSdkVersion() {
    std::stringstream ss;
    ss << ob_get_major_version() << "."
       << ob_get_minor_version() << "."
       << ob_get_patch_version();
    return ss.str();
}

} // namespace ob_allinone
