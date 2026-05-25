#include <libobsensor/ObSensor.hpp>
#include <iostream>
#include <iomanip>
#include <cmath>

const char* sensorName(OBSensorType t) {
    switch(t) {
        case OB_SENSOR_IR: return "IR";
        case OB_SENSOR_COLOR: return "COLOR";
        case OB_SENSOR_DEPTH: return "DEPTH";
        case OB_SENSOR_ACCEL: return "ACCEL";
        case OB_SENSOR_GYRO: return "GYRO";
        case OB_SENSOR_IR_LEFT: return "IR_LEFT";
        case OB_SENSOR_IR_RIGHT: return "IR_RIGHT";
        case OB_SENSOR_RAW_PHASE: return "RAW_PHASE";
        case OB_SENSOR_CONFIDENCE: return "CONFIDENCE";
        default: return "?";
    }
}

int main() {
    ob::Context ctx;
    ctx.enableNetDeviceEnumeration(true);
    auto devList = ctx.queryDeviceList();
    if (!devList || devList->getCount() == 0) {
        std::cerr << "No device" << std::endl;
        return 1;
    }
    auto dev = devList->getDevice(0);
    auto info = dev->getDeviceInfo();
    std::cout << "Device: " << info->getName() << std::endl;

    // Sensors
    auto sensors = dev->getSensorList();
    std::cout << "\n=== Sensors ===" << std::endl;
    for (uint32_t i = 0; i < sensors->getCount(); i++) {
        auto st = sensors->getSensorType(i);
        std::cout << "  " << i << ": " << sensorName(st) << " (type=" << (int)st << ")" << std::endl;
    }

    // Check stream profiles
    auto pipe = std::make_shared<ob::Pipeline>(dev);
    std::cout << "\n=== Stream Profiles ===" << std::endl;
    OBSensorType checkTypes[] = {OB_SENSOR_IR_LEFT, OB_SENSOR_IR_RIGHT, OB_SENSOR_DEPTH, OB_SENSOR_COLOR, OB_SENSOR_IR};
    for (auto st : checkTypes) {
        auto profiles = pipe->getStreamProfileList(st);
        if (profiles && profiles->getCount() > 0) {
            std::cout << "  " << sensorName(st) << ": " << profiles->getCount() << " profiles" << std::endl;
            for (uint32_t j = 0; j < std::min((uint32_t)3, profiles->getCount()); j++) {
                auto p = profiles->getProfile(j);
                if (p && p->is<ob::VideoStreamProfile>()) {
                    auto vp = p->as<ob::VideoStreamProfile>();
                    std::cout << "    " << vp->getWidth() << "x" << vp->getHeight()
                              << "@" << vp->getFps() << "fps fmt=" << (int)vp->getFormat() << std::endl;
                }
            }
        } else {
            std::cout << "  " << sensorName(st) << ": NO PROFILES" << std::endl;
        }
    }

    // Configure and start pipeline to get calibration
    auto cfg = std::make_shared<ob::Config>();
    auto leftProfiles = pipe->getStreamProfileList(OB_SENSOR_IR_LEFT);
    auto rightProfiles = pipe->getStreamProfileList(OB_SENSOR_IR_RIGHT);
    if (leftProfiles && leftProfiles->getCount() > 0)
        cfg->enableStream(leftProfiles->getProfile(0));
    if (rightProfiles && rightProfiles->getCount() > 0)
        cfg->enableStream(rightProfiles->getProfile(0));

    try {
        OBCalibrationParam calib = pipe->getCalibrationParam(cfg);
        std::cout << "\n=== OBCalibrationParam ===" << std::endl;
        for (int s = 0; s < OB_SENSOR_TYPE_COUNT; s++) {
            auto& intrin = calib.intrinsics[s];
            if (intrin.fx > 0) {
                std::cout << "  " << sensorName((OBSensorType)s) << "(" << s << "):"
                          << " fx=" << intrin.fx << " fy=" << intrin.fy
                          << " cx=" << intrin.cx << " cy=" << intrin.cy
                          << " " << intrin.width << "x" << intrin.height << std::endl;
            }
        }

        std::cout << "\n=== Extrinsics ===" << std::endl;
        for (int src = 0; src < OB_SENSOR_TYPE_COUNT; src++) {
            for (int dst = 0; dst < OB_SENSOR_TYPE_COUNT; dst++) {
                auto& ex = calib.extrinsics[src][dst];
                float tmag = std::fabs(ex.trans[0]) + std::fabs(ex.trans[1]) + std::fabs(ex.trans[2]);
                if (tmag > 0.001f) {
                    std::cout << "  " << sensorName((OBSensorType)src) << "(" << src
                              << ") -> " << sensorName((OBSensorType)dst) << "(" << dst
                              << "): trans=[" << ex.trans[0] << " " << ex.trans[1] << " " << ex.trans[2] << "]mm" << std::endl;
                }
            }
        }
    } catch (ob::Error& e) {
        std::cerr << "Calibration failed: " << e.what() << std::endl;
    }

    return 0;
}
