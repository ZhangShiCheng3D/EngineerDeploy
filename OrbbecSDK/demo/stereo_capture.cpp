// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.


#include <libobsensor/ObSensor.hpp>
#include <iostream>
#include <fstream>
#include <string>
#include <iomanip>
#include <chrono>
#include <vector>
#include <cstring>
#include <memory>
#include <algorithm>

#ifdef _WIN32
#include <windows.h>
#endif


bool saveGrayBMP(const std::string& filename, const uint8_t* data, int width, int height) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;

    const int rowSize = ((width + 3) / 4) * 4;
    const int imageSize = rowSize * height;
    const int headerSize = 54;
    const int paletteSize = 256 * 4;
    const int fileSize = headerSize + paletteSize + imageSize;

    uint8_t fileHeader[14] = {
        'B', 'M',
        (uint8_t)(fileSize & 0xFF),
        (uint8_t)((fileSize >> 8) & 0xFF),
        (uint8_t)((fileSize >> 16) & 0xFF),
        (uint8_t)((fileSize >> 24) & 0xFF),
        0, 0, 0, 0,
        (uint8_t)((headerSize + paletteSize) & 0xFF),
        (uint8_t)(((headerSize + paletteSize) >> 8) & 0xFF),
        0, 0
    };

    uint8_t dibHeader[40] = {
        40, 0, 0, 0,
        (uint8_t)(width & 0xFF),
        (uint8_t)((width >> 8) & 0xFF),
        (uint8_t)((width >> 16) & 0xFF),
        (uint8_t)((width >> 24) & 0xFF),
        (uint8_t)(height & 0xFF),
        (uint8_t)((height >> 8) & 0xFF),
        (uint8_t)((height >> 16) & 0xFF),
        (uint8_t)((height >> 24) & 0xFF),
        1, 0,
        8, 0,
        0, 0, 0, 0,
        (uint8_t)(imageSize & 0xFF),
        (uint8_t)((imageSize >> 8) & 0xFF),
        (uint8_t)((imageSize >> 16) & 0xFF),
        (uint8_t)((imageSize >> 24) & 0xFF),
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 1, 0, 0,
        0, 0, 0, 0
    };

    file.write(reinterpret_cast<char*>(fileHeader), 14);
    file.write(reinterpret_cast<char*>(dibHeader), 40);

    for (int i = 0; i < 256; ++i) {
        uint8_t color[4] = { (uint8_t)i, (uint8_t)i, (uint8_t)i, 0 };
        file.write(reinterpret_cast<char*>(color), 4);
    }

    std::vector<uint8_t> row(rowSize, 0);
    for (int y = height - 1; y >= 0; --y) {
        memcpy(row.data(), data + y * width, width);
        file.write(reinterpret_cast<char*>(row.data()), rowSize);
    }

    return file.good();
}


bool saveRGBBMP(const std::string& filename, const uint8_t* data, int width, int height) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;

    const int rowSize = ((width * 3 + 3) / 4) * 4;
    const int imageSize = rowSize * height;
    const int headerSize = 54;
    const int fileSize = headerSize + imageSize;

    uint8_t fileHeader[14] = {
        'B', 'M',
        (uint8_t)(fileSize & 0xFF),
        (uint8_t)((fileSize >> 8) & 0xFF),
        (uint8_t)((fileSize >> 16) & 0xFF),
        (uint8_t)((fileSize >> 24) & 0xFF),
        0, 0, 0, 0,
        (uint8_t)(headerSize & 0xFF),
        (uint8_t)((headerSize >> 8) & 0xFF),
        0, 0
    };

    uint8_t dibHeader[40] = {
        40, 0, 0, 0,
        (uint8_t)(width & 0xFF),
        (uint8_t)((width >> 8) & 0xFF),
        (uint8_t)((width >> 16) & 0xFF),
        (uint8_t)((width >> 24) & 0xFF),
        (uint8_t)(height & 0xFF),
        (uint8_t)((height >> 8) & 0xFF),
        (uint8_t)((height >> 16) & 0xFF),
        (uint8_t)((height >> 24) & 0xFF),
        1, 0,
        24, 0,
        0, 0, 0, 0,
        (uint8_t)(imageSize & 0xFF),
        (uint8_t)((imageSize >> 8) & 0xFF),
        (uint8_t)((imageSize >> 16) & 0xFF),
        (uint8_t)((imageSize >> 24) & 0xFF),
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0,
        0, 0, 0, 0
    };

    file.write(reinterpret_cast<char*>(fileHeader), 14);
    file.write(reinterpret_cast<char*>(dibHeader), 40);

    std::vector<uint8_t> row(rowSize, 0);
    for (int y = height - 1; y >= 0; --y) {
        for (int x = 0; x < width; ++x) {
            // RGB to BGR
            row[x * 3 + 0] = data[(y * width + x) * 3 + 2];
            row[x * 3 + 1] = data[(y * width + x) * 3 + 1];
            row[x * 3 + 2] = data[(y * width + x) * 3 + 0];
        }
        file.write(reinterpret_cast<char*>(row.data()), rowSize);
    }

    return file.good();
}


bool saveRawData(const std::string& filename, const void* data, size_t size) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;
    file.write(static_cast<const char*>(data), size);
    return file.good();
}


bool saveRGBPPM(const std::string& filename, const uint8_t* data, int width, int height) {
    std::ofstream file(filename, std::ios::binary);
    if (!file) return false;
    
    file << "P6\n" << width << " " << height << "\n255\n";
    file.write(reinterpret_cast<const char*>(data), width * height * 3);
    return file.good();
}


std::shared_ptr<ob::StreamProfile> selectProfile(ob::Pipeline& pipe, OBSensorType sensorType,
                                                  int targetWidth, int targetHeight, int targetFps, OBFormat targetFormat) {
    auto profileList = pipe.getStreamProfileList(sensorType);
    if (!profileList || profileList->getCount() == 0) {
        return nullptr;
    }

    std::shared_ptr<ob::StreamProfile> exactMatch;
    std::shared_ptr<ob::StreamProfile> sameFormatMatch;
    std::shared_ptr<ob::StreamProfile> anyMatch;

    for (uint32_t i = 0; i < profileList->getCount(); ++i) {
        auto profile = profileList->getProfile(i);
        if (!profile) continue;

        if (!anyMatch) {
            anyMatch = profile;
        }

        if (profile->getFormat() != targetFormat) {
            continue;
        }

        if (!sameFormatMatch) {
            sameFormatMatch = profile;
        }

        if (!profile->is<ob::VideoStreamProfile>()) {
            continue;
        }

        auto vp = profile->as<ob::VideoStreamProfile>();
        if (static_cast<int>(vp->getWidth()) == targetWidth &&
            static_cast<int>(vp->getHeight()) == targetHeight &&
            static_cast<int>(vp->getFps()) == targetFps) {
            exactMatch = profile;
            break;
        }
    }

    if (exactMatch) return exactMatch;
    if (sameFormatMatch) return sameFormatMatch;
    return anyMatch;
}

int main(int argc, char** argv) try {
#ifdef _WIN32

    SetConsoleOutputCP(CP_UTF8);
#endif
    std::cout << "=== Stereo Image Capture ===" << std::endl;
    std::cout << std::endl;


    bool useColor = false;
    // Network device: use lower resolution to avoid bandwidth issues
    int width = 640;
    int height = 480;
    int fps = 30;
    
    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--color" || arg == "-c") {
            useColor = true;
        }
        else if ((arg == "--resolution" || arg == "-r") && i + 1 < argc) {
            std::string res = argv[++i];
            if (res == "640x480") { width = 640; height = 480; }
            else if (res == "1280x720") { width = 1280; height = 720; }
            else if (res == "1280x800") { width = 1280; height = 800; }
            else if (res == "1920x1080") { width = 1920; height = 1080; }
        }
    }

    std::cout << "Configuration:" << std::endl;
    std::cout << "  Image type: " << (useColor ? "RGB Color" : "Grayscale IR") << std::endl;
    std::cout << "  Resolution: " << width << "x" << height << std::endl;
    std::cout << "  FPS: " << fps << std::endl;
    std::cout << std::endl;


    std::cout << "Initializing device..." << std::endl;
    

    ob::Context context;
    auto deviceList = context.queryDeviceList();
    if (deviceList->getCount() == 0) {
        std::cerr << "[Error] No device found" << std::endl;
        return 1;
    }
    

    auto device = deviceList->getDevice(0);
    

    ob::Pipeline pipe(device);
    auto devInfo = device->getDeviceInfo();
    std::cout << "Device info:" << std::endl;
    std::cout << "  - Name: " << devInfo->getName() << std::endl;
    std::cout << "  - Serial: " << devInfo->getSerialNumber() << std::endl;
    std::cout << "  - Firmware: " << devInfo->getFirmwareVersion() << std::endl;
    std::cout << std::endl;


    auto config = std::make_shared<ob::Config>();


    bool hasLeftIR = false;
    bool hasRightIR = false;
    bool hasColor = false;
    bool hasIR = false;
    
    auto sensorList = device->getSensorList();
    std::cout << "Available sensors:" << std::endl;
    for (uint32_t i = 0; i < sensorList->getCount(); i++) {
        auto sensorType = sensorList->getSensorType(i);
        switch (sensorType) {
            case OB_SENSOR_IR_LEFT: hasLeftIR = true; std::cout << "  - Left IR (IR_LEFT)" << std::endl; break;
            case OB_SENSOR_IR_RIGHT: hasRightIR = true; std::cout << "  - Right IR (IR_RIGHT)" << std::endl; break;
            case OB_SENSOR_COLOR: hasColor = true; std::cout << "  - Color (COLOR)" << std::endl; break;
            case OB_SENSOR_IR: hasIR = true; std::cout << "  - IR (IR)" << std::endl; break;
            case OB_SENSOR_DEPTH: std::cout << "  - Depth (DEPTH)" << std::endl; break;
            default: break;
        }
    }
    std::cout << std::endl;

    // Configure streams based on parameters
    std::cout << "Enabling streams..." << std::endl;

    auto enableStreamProfile = [&](OBSensorType sensorType, int targetW, int targetH, int targetFps, OBFormat format, const std::string& label) {
        auto profile = selectProfile(pipe, sensorType, targetW, targetH, targetFps, format);
        if (!profile) {
            std::cerr << "  [Error] Stream profile not found for " << label << std::endl;
            return false;
        }
        config->enableStream(profile);
        if (profile->is<ob::VideoStreamProfile>()) {
            auto vp = profile->as<ob::VideoStreamProfile>();
            std::cout << "  - " << label << ": " << vp->getWidth() << "x" << vp->getHeight() << "@" << vp->getFps() << "fps, ";
            std::cout << (format == OB_FORMAT_RGB ? "RGB" : (format == OB_FORMAT_Y8 ? "Y8" : "Other")) << std::endl;
            if (static_cast<int>(vp->getWidth()) != targetW || static_cast<int>(vp->getHeight()) != targetH) {
                std::cout << "    (Note: Device doesn't support " << targetW << "x" << targetH << ", using fallback)" << std::endl;
            }
        }
        else {
            std::cout << "  - " << label << ": enabled" << std::endl;
        }
        return true;
    };


    if (useColor && hasColor) {

        enableStreamProfile(OB_SENSOR_COLOR, width, height, fps, OB_FORMAT_RGB, "Color");
    }
    else {

        if (hasLeftIR) {
            enableStreamProfile(OB_SENSOR_IR_LEFT, width, height, fps, OB_FORMAT_Y8, "Left IR");
        }
        if (hasRightIR) {
            enableStreamProfile(OB_SENSOR_IR_RIGHT, width, height, fps, OB_FORMAT_Y8, "Right IR");
        }
        if (!hasLeftIR && !hasRightIR && hasIR) {
            enableStreamProfile(OB_SENSOR_IR, width, height, fps, OB_FORMAT_Y8, "IR");
        }
    }


    // Disable frame aggregation for network devices
    // config->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_FULL_FRAME_REQUIRE);
    std::cout << "  - Sync: Disabled" << std::endl;


    std::cout << std::endl;
    std::cout << "Starting pipeline..." << std::endl;
    pipe.start(config);


    std::cout << "Warming up..." << std::endl;
    for (int i = 0; i < 5; ++i) {
        auto frameSet = pipe.waitForFrameset(5000);
        if (frameSet) {
            std::cout << "  Warm-up frame " << (i + 1) << "/5" << std::endl;
        }
    }


    std::cout << std::endl;
    std::cout << "Capturing frame..." << std::endl;
    auto frameSet = pipe.waitForFrameset(10000); 
    
    if (!frameSet) {
        std::cerr << "[Error] Failed to capture frame" << std::endl;
        pipe.stop();
        return 1;
    }


    pipe.stop();
    std::cout << "Pipeline stopped" << std::endl;
    std::cout << std::endl;


    uint64_t fileTimestamp = std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();


    // debug: print frameset info
    std::cout << "frameset count: " << frameSet->getCount() << std::endl;
    for (uint32_t i = 0; i < frameSet->getCount(); ++i) {
        auto f = frameSet->getFrameByIndex(i);
        if (f) {
            std::cout << "  - frame type: " << f->getType() << std::endl;
        }
    }

    std::cout << "Saving images..." << std::endl;
    
    int savedCount = 0;
    std::vector<uint64_t> timestamps;

    if (hasLeftIR) {
        auto frame = frameSet->getFrame(OB_FRAME_IR_LEFT);
        if (!frame) {
            std::cout << "  [Warning] Left IR not captured" << std::endl;
        }
        else {
        auto videoFrame = frame->as<ob::VideoFrame>();
        if (videoFrame) {
            int w = videoFrame->getWidth();
            int h = videoFrame->getHeight();
            uint64_t ts = videoFrame->getTimeStampUs() / 1000;
            timestamps.push_back(ts);
            
            std::string bmpFile = "left_" + std::to_string(fileTimestamp) + ".bmp";
            saveGrayBMP(bmpFile, static_cast<const uint8_t*>(videoFrame->getData()), w, h);
            
            std::string rawFile = "left_" + std::to_string(fileTimestamp) + ".raw";
            saveRawData(rawFile, videoFrame->getData(), videoFrame->getDataSize());
            
            std::cout << "  [Left IR]" << std::endl;
            std::cout << "    File: " << bmpFile << ", " << rawFile << std::endl;
            std::cout << "    Resolution: " << w << "x" << h << std::endl;
            std::cout << "    Timestamp: " << ts << " ms" << std::endl;
            savedCount++;
        }
        }
    }


    if (hasRightIR) {
        auto frame = frameSet->getFrame(OB_FRAME_IR_RIGHT);
        if (!frame) {
            std::cout << "  [Warning] Left IR not captured" << std::endl;
        }
        else {
        auto videoFrame = frame->as<ob::VideoFrame>();
        if (videoFrame) {
            int w = videoFrame->getWidth();
            int h = videoFrame->getHeight();
            uint64_t ts = videoFrame->getTimeStampUs() / 1000;
            timestamps.push_back(ts);
            
            std::string bmpFile = "right_" + std::to_string(fileTimestamp) + ".bmp";
            saveGrayBMP(bmpFile, static_cast<const uint8_t*>(videoFrame->getData()), w, h);
            
            std::string rawFile = "right_" + std::to_string(fileTimestamp) + ".raw";
            saveRawData(rawFile, videoFrame->getData(), videoFrame->getDataSize());
            
            std::cout << "  [Right IR]" << std::endl;
            std::cout << "    File: " << bmpFile << ", " << rawFile << std::endl;
            std::cout << "    Resolution: " << w << "x" << h << std::endl;
            std::cout << "    Timestamp: " << ts << " ms" << std::endl;
            savedCount++;
        }
        }
    }

    // Save IR if no stereo
    if (!hasLeftIR && !hasRightIR && hasIR) {
        auto frame = frameSet->getFrame(OB_FRAME_IR);
        auto videoFrame = frame->as<ob::VideoFrame>();
        if (videoFrame) {
            int w = videoFrame->getWidth();
            int h = videoFrame->getHeight();
            uint64_t ts = videoFrame->getTimeStampUs() / 1000;
            timestamps.push_back(ts);
            
            std::string bmpFile = "ir_" + std::to_string(fileTimestamp) + ".bmp";
            saveGrayBMP(bmpFile, static_cast<const uint8_t*>(videoFrame->getData()), w, h);
            
            std::string rawFile = "ir_" + std::to_string(fileTimestamp) + ".raw";
            saveRawData(rawFile, videoFrame->getData(), videoFrame->getDataSize());
            
            std::cout << "  [IR]" << std::endl;
            std::cout << "    File: " << bmpFile << ", " << rawFile << std::endl;
            std::cout << "    Resolution: " << w << "x" << h << std::endl;
            std::cout << "    Timestamp: " << ts << " ms" << std::endl;
            savedCount++;
        }
    }

    if (useColor && hasColor) {
        auto frame = frameSet->getFrame(OB_FRAME_COLOR);
        auto videoFrame = frame->as<ob::VideoFrame>();
        if (videoFrame) {
            int w = videoFrame->getWidth();
            int h = videoFrame->getHeight();
            OBFormat format = videoFrame->getFormat();
            uint64_t ts = videoFrame->getTimeStampUs() / 1000;
            timestamps.push_back(ts);
            
            std::cout << "  [Color]" << std::endl;
            std::cout << "    Resolution: " << w << "x" << h << std::endl;
            std::cout << "    Format: " << (format == OB_FORMAT_RGB ? "RGB" : "Other") << std::endl;
            std::cout << "    Timestamp: " << ts << " ms" << std::endl;
            
            if (format == OB_FORMAT_RGB) {
                std::string bmpFile = "color_" + std::to_string(fileTimestamp) + ".bmp";
                saveRGBBMP(bmpFile, static_cast<const uint8_t*>(videoFrame->getData()), w, h);
                
                std::string ppmFile = "color_" + std::to_string(fileTimestamp) + ".ppm";
                saveRGBPPM(ppmFile, static_cast<const uint8_t*>(videoFrame->getData()), w, h);
                
                std::string rawFile = "color_" + std::to_string(fileTimestamp) + ".raw";
                saveRawData(rawFile, videoFrame->getData(), videoFrame->getDataSize());
                
                std::cout << "    �ļ�: " << bmpFile << ", " << ppmFile << ", " << rawFile << std::endl;
            }
            else {
                std::string rawFile = "color_" + std::to_string(fileTimestamp) + ".raw";
                saveRawData(rawFile, videoFrame->getData(), videoFrame->getDataSize());
                std::cout << "    File: " << rawFile << " (raw format)" << std::endl;
            }
            savedCount++;
        }
    }

    // Timestamp sync check
    std::cout << std::endl;
    std::cout << "Sync info:" << std::endl;
    if (timestamps.size() >= 2) {
        uint64_t minTs = *std::min_element(timestamps.begin(), timestamps.end());
        uint64_t maxTs = *std::max_element(timestamps.begin(), timestamps.end());
        int64_t diff = static_cast<int64_t>(maxTs) - static_cast<int64_t>(minTs);
        std::cout << "  Timestamp diff: " << diff << " ms" << std::endl;
        if (diff <= 5) {
            std::cout << "  Status: Perfect sync" << std::endl;
        }
        else if (diff <= 33) {
            std::cout << "  Status: Acceptable (<1 frame)" << std::endl;
        }
        else {
            std::cout << "  Status: Poor sync" << std::endl;
        }
    }
    std::cout << "  Frame system timestamp: " << frameSet->getSystemTimeStampUs() / 1000 << " ms" << std::endl;

    std::cout << std::endl;
    std::cout << "=== Capture Complete ===" << std::endl;
    std::cout << "Saved " << savedCount << " images to current directory" << std::endl;
    std::cout << std::endl;
    std::cout << "Usage:" << std::endl;
    std::cout << "  stereo_capture.exe        - Capture grayscale IR images" << std::endl;
    std::cout << "  stereo_capture.exe --color - Capture RGB color images" << std::endl;
    std::cout << "  stereo_capture.exe -r 640x480 - Use 640x480 resolution" << std::endl;

    return 0;
}
catch (ob::Error& e) {
    std::cerr << std::endl;
    std::cerr << "[SDK Error]" << std::endl;
    std::cerr << "  Function: " << e.getFunction() << std::endl;
    std::cerr << "  Args: " << e.getArgs() << std::endl;
    std::cerr << "  Message: " << e.what() << std::endl;
    std::cerr << "  Type: " << e.getExceptionType() << std::endl;
    return 1;
}
catch (std::exception& e) {
    std::cerr << "[Exception] " << e.what() << std::endl;
    return 1;
}
