// Copyright (c) Orbbec Inc. All Rights Reserved.
// Licensed under the MIT License.

#include <libobsensor/ObSensor.hpp>
#include <opencv2/opencv.hpp>
#include <iostream>

std::string Target_Ip = "192.168.1.111";
std::map <std::string, std::shared_ptr<ob::Pipeline>>  pipesIp;
std::map<std::string, std::shared_ptr<ob::FrameSet>> framesets;
std::map<std::string, std::shared_ptr<ob::Device>> Devices;
std::mutex  framesetMutex;

void startStream(std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes);
void stopStream(std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes);
std::vector<int> findNearestNonZeroDistances(const cv::Mat& depthImage);
cv::Mat applyBorderToRGB(const std::vector<int>& distances, const cv::Mat& rgbImage);
int GetPara(std::shared_ptr<ob::Pipeline> pipe);
int SetPara(std::shared_ptr<ob::Device> device);

int main() {
    // 抑制 OpenCV 4.x 加载并行后端时的 INFO 日志输出
    cv::utils::logging::setLogLevel(cv::utils::logging::LOG_LEVEL_WARNING);

    ob::Context ctx;
    int devCount = 0;
    std::shared_ptr<ob::DeviceList> devList;

    int ii = 0;
    while (devCount <= 0) {
        // Query the list of connected devices
        devList = ctx.queryDeviceList();
        // Get the number of connected devices3
        devCount = devList->getCount();
        _sleep(100);
        ii++;
        if (ii > 20) {
            printf("未找到相机！\n");
            return -1;
        }

    }

    // Create a pipeline for each device
    for (int i = 0; i < devCount; i++) {
        // Get the device from device list
        auto dev = devList->getDevice(i);
        auto IpAdr = devList->getIpAddress(i);

        if (IpAdr != Target_Ip) {
            continue;
        }

        // Create a pipeline for the device
        auto pipe = std::make_shared<ob::Pipeline>(dev);

        // Add the pipeline to the map of pipelines
        pipesIp.insert({ IpAdr, pipe });
        Devices.insert({ IpAdr, dev });

    }

    // 使用 count() 查找
    if (Devices.count(Target_Ip) <= 0) {
        printf("未找到目标相机！\n");
        return -2;
    }

    //参数设定在打开数据流之前
    SetPara(Devices[Target_Ip]);

    auto decodeFilter = std::make_shared<ob::FormatConvertFilter>();
    auto rgbToBgrFilter = std::make_shared<ob::FormatConvertFilter>();
    startStream(pipesIp);


    //参数获取
    //GetPara(pipesIp[Target_Ip]);
    //SetPara(Devices[Target_Ip]);



    const std::string depthImageWindow = "MyDepthImage";
    const std::string colorImageWindow = "MyColorImage";
    cv::namedWindow(depthImageWindow, cv::WINDOW_AUTOSIZE);
    cv::namedWindow(colorImageWindow, cv::WINDOW_AUTOSIZE);

    while (true) {
        // Get the latest frames from all devices
        //多相机采集
        //int ii = 0;
        //for (auto& item : framesets) {
        //    std::lock_guard<std::mutex> lock(framesetMutex);
        //    auto                        deviceIp = item.first;
        //    //auto& frameset = item.second;
        //    item.second = pipesIp[CameraIps[ii]]->waitForFrameset(100);
        //    ii++;
        //}

        //单相机采集
        /*std::lock_guard<std::mutex> lock(framesetMutex);
        std::shared_ptr<ob::FrameSet> frameSet = framesets[Target_Ip];*/
        std::shared_ptr<ob::FrameSet> frameSet = pipesIp[Target_Ip]->waitForFrameset(50);
        if (!frameSet) {
            continue;
        }

        auto depthFrame = frameSet->getFrame(OB_FRAME_DEPTH);
        auto colorFrame = frameSet->getFrame(OB_FRAME_COLOR);
        if (!depthFrame || !colorFrame) {
            continue;
        }
        auto depthFramePtr = depthFrame->as<ob::DepthFrame>();
        auto colorFramePtr = colorFrame->as<ob::ColorFrame>();

        if (colorFramePtr->format() != OB_FORMAT_RGB) {
            if (colorFramePtr->format() == OB_FORMAT_MJPG) {
                decodeFilter->setFormatConvertType(FORMAT_MJPG_TO_RGB);
            }
            else if (colorFramePtr->format() == OB_FORMAT_UYVY) {
                decodeFilter->setFormatConvertType(FORMAT_UYVY_TO_RGB);
            }
            else if (colorFramePtr->format() == OB_FORMAT_YUYV) {
                decodeFilter->setFormatConvertType(FORMAT_YUYV_TO_RGB);
            }
            else {
                std::cout << "Color format is not support!" << std::endl;
                continue;
            }
            auto processed = decodeFilter->process(colorFramePtr);
            if (!processed) continue;
            colorFramePtr = processed->as<ob::ColorFrame>();
        }

        // Processed the color frames to BGR format, use OpenCV to save to disk.
        auto processedBGR = rgbToBgrFilter->process(colorFramePtr);
        if (!processedBGR) continue;
        colorFramePtr = processedBGR->as<ob::ColorFrame>();

        cv::Mat depthMat(depthFramePtr->height(), depthFramePtr->width(), CV_16UC1, depthFramePtr->data());
        cv::Mat ColorMat(colorFramePtr->height(), colorFramePtr->width(), CV_8UC3, colorFramePtr->data());
        // 深拷贝：避免调试断点期间 SDK 回收帧内存导致 cv::Mat 悬空
        depthMat = depthMat.clone();
        ColorMat = ColorMat.clone();

        //裁减RGB和深度区域一致
       /* auto distances = findNearestNonZeroDistances(depthMat);
        auto rgbMat = applyBorderToRGB(distances, ColorMat);*/

        cv::Mat colored_depth;
        cv::Mat depth_normalized;
        normalize(depthMat, depth_normalized, 0, 255, cv::NORM_MINMAX, CV_8U);
        applyColorMap(depth_normalized, colored_depth, cv::COLORMAP_JET);
        cv::imshow(depthImageWindow, colored_depth);
        cv::imshow(colorImageWindow, ColorMat);

        static int Count = 0;
        unsigned char key = cv::waitKey(1);
        if (key == 'q' || key == 'Q') {
            break;
        }
        if (key == 's' || key == 'S') {
            Count++;
            std::string imgname = "DepthImage-" + std::to_string(Count) + ".png";
            cv::imwrite(imgname, depthMat);

            /*imgname = "ColorDepImage-" + to_string(Count) + ".png";
            imwrite(imgname, colored_depth);*/

            imgname = "RgbImage-" + std::to_string(Count) + ".png";
            cv::imwrite(imgname, ColorMat);
        }
    }

    // Stop all streams and clear the framesets
    stopStream(pipesIp);

    return 0;
}

void startStream(std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes) {

    try
    {
        for (auto& item : pipes) {
            std::string   deviceIp = item.first;
            auto& pipe = item.second;

            std::shared_ptr<ob::DeviceInfo> info = Devices[deviceIp]->getDeviceInfo();
            const char* name = info->name();
            std::string modelName(name);
            if (modelName.find("435") != std::string::npos) {
                // config to enable depth and color streams
                std::shared_ptr<ob::Config> config = std::make_shared<ob::Config>();


                /* config->enableStream(OB_STREAM_COLOR);
                 config->enableStream(OB_STREAM_DEPTH);*/

                 // Set the frame aggregate output mode to all type frame require.


                auto depthProfiles = pipe->getStreamProfileList(OB_SENSOR_DEPTH);
                std::shared_ptr<ob::VideoStreamProfile> depthProfile = nullptr;
                try
                {
                    depthProfile = depthProfiles->getVideoStreamProfile(1280, 800, OB_FORMAT_Y16, 10);
                }
                catch (const std::exception&)
                {
                    depthProfile = std::const_pointer_cast<ob::StreamProfile>(depthProfiles->getProfile(OB_PROFILE_DEFAULT))->as<ob::VideoStreamProfile>();
                }

                config->enableStream(depthProfile);
                std::cout << "[435] Depth profile: " << depthProfile->width() << "x" << depthProfile->height()
                          << " fmt=" << depthProfile->getFormat() << " fps=" << depthProfile->fps() << std::endl;

                auto colorProfiles = pipe->getStreamProfileList(OB_SENSOR_COLOR);
                std::shared_ptr<ob::VideoStreamProfile> colorProfile = nullptr;
                try
                {
                    colorProfile = colorProfiles->getVideoStreamProfile(1280, 800, OB_FORMAT_MJPG, 10);
                }
                catch (const std::exception&)
                {
                    colorProfile = std::const_pointer_cast<ob::StreamProfile>(colorProfiles->getProfile(OB_PROFILE_DEFAULT))->as<ob::VideoStreamProfile>();
                }
                config->enableStream(colorProfile);
                std::cout << "[435] Color profile: " << colorProfile->width() << "x" << colorProfile->height()
                          << " fmt=" << colorProfile->getFormat() << " fps=" << colorProfile->fps() << std::endl;

                // 注意：Gemini 435/335 在特定固件/分辨率下可能仅支持硬对齐，软对齐可能不生效
                config->setAlignMode(ALIGN_D2C_SW_MODE);
                config->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE);

                //config->setAlignMode(ALIGN_D2C_HW_MODE);
               


                // start pipeline and pass the callback function to receive the frames
              /*  pipe->start(config, [deviceIp](std::shared_ptr<ob::FrameSet> frameSet) {
                    std::lock_guard<std::mutex> lock(framesetMutex);
                    framesets[deviceIp] = frameSet;
                    });*/
                pipe->start(config);
            }
            else if (modelName.find("335") != std::string::npos) {
                // config to enable depth and color streams
                std::shared_ptr<ob::Config> config = std::make_shared<ob::Config>();


                /* config->enableStream(OB_STREAM_COLOR);
                 config->enableStream(OB_STREAM_DEPTH);*/

                 // Set the frame aggregate output mode to all type frame require.


                auto depthProfiles = pipe->getStreamProfileList(OB_SENSOR_DEPTH);
                std::shared_ptr<ob::VideoStreamProfile> depthProfile = nullptr;
                try
                {
                    depthProfile = depthProfiles->getVideoStreamProfile(640, 400, OB_FORMAT_Y16, 10);
                }
                catch (const std::exception&)
                {
                    depthProfile = std::const_pointer_cast<ob::StreamProfile>(depthProfiles->getProfile(OB_PROFILE_DEFAULT))->as<ob::VideoStreamProfile>();
                }

                config->enableStream(depthProfile);
                std::cout << "[335] Depth profile: " << depthProfile->width() << "x" << depthProfile->height()
                          << " fmt=" << depthProfile->getFormat() << " fps=" << depthProfile->fps() << std::endl;

                auto colorProfiles = pipe->getStreamProfileList(OB_SENSOR_COLOR);
                std::shared_ptr<ob::VideoStreamProfile> colorProfile = nullptr;
                try
                {
                    colorProfile = colorProfiles->getVideoStreamProfile(640, 400, OB_FORMAT_YUYV, 10);
                }
                catch (const std::exception&)
                {
                    colorProfile = std::const_pointer_cast<ob::StreamProfile>(colorProfiles->getProfile(OB_PROFILE_DEFAULT))->as<ob::VideoStreamProfile>();
                }
                config->enableStream(colorProfile);
                std::cout << "[335] Color profile: " << colorProfile->width() << "x" << colorProfile->height()
                          << " fmt=" << colorProfile->getFormat() << " fps=" << colorProfile->fps() << std::endl;

                // 注意：Gemini 435/335 在特定固件/分辨率下可能仅支持硬对齐，软对齐可能不生效
                config->setAlignMode(ALIGN_D2C_HW_MODE);

                config->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE);

                 //config->setAlignMode(ALIGN_D2C_HW_MODE);
                  
                // start pipeline and pass the callback function to receive the frames
              /*  pipe->start(config, [deviceIp](std::shared_ptr<ob::FrameSet> frameSet) {
                    std::lock_guard<std::mutex> lock(framesetMutex);
                    framesets[deviceIp] = frameSet;
                    });*/
                pipe->start(config);
            }
            else {
                printf("未找到匹配的相机类型");
            }
        }
    }
    catch (const std::exception& e)
    {
        std::string strEr = e.what();
        int aa = 0;
        aa = aa + 1;
    }

}

void stopStream(std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes) {
    for (auto& item : pipes) {
        auto& pipe = item.second;
        //stop the pipeline
        pipe->stop();
    }

    //td::lock_guard<std::mutex> lock(framesetMutex);
    framesets.clear();
}

std::vector<int> findNearestNonZeroDistances(const cv::Mat& depthImage) {
    int top = depthImage.rows, bottom = depthImage.rows;
    int left = depthImage.cols, right = depthImage.cols;

    for (int y = 0; y < depthImage.rows; ++y) {
        for (int x = 0; x < depthImage.cols; ++x) {
            uint16_t value = depthImage.at<uint16_t>(y, x);
            if (value != 0) {
                top = std::min(top, y);
                left = std::min(left, x);
                break;
            }
        }
        for (int x = depthImage.cols - 1; x >= 0; --x) {
            uint16_t value = depthImage.at<uint16_t>(y, x);
            if (value != 0) {
                right = std::min(right, depthImage.cols - 1 - x);
                break;
            }
        }
    }

    for (int x = 0; x < depthImage.cols; ++x) {
        for (int y = depthImage.rows - 1; y >= 0; --y) {
            uint16_t value = depthImage.at<uint16_t>(y, x);
            if (value != 0) {
                bottom = std::min(bottom, depthImage.rows - 1 - y);
                break;
            }
        }
    }

    return { top, bottom, left, right };
}
cv::Mat applyBorderToRGB(const std::vector<int>& distances, const cv::Mat& rgbImage) {
    cv::Mat outputImage;
    outputImage = rgbImage.clone();

    // 上下左右分别填充黑色边框
    cv::Rect topROI(0, 0, rgbImage.cols, distances[0]);
    cv::Rect bottomROI(0, rgbImage.rows - distances[1], rgbImage.cols, distances[1]);
    cv::Rect leftROI(0, 0, distances[2], rgbImage.rows);
    cv::Rect rightROI(rgbImage.cols - distances[3], 0, distances[3], rgbImage.rows);

    outputImage(topROI).setTo(cv::Scalar(0, 0, 0));
    outputImage(bottomROI).setTo(cv::Scalar(0, 0, 0));
    outputImage(leftROI).setTo(cv::Scalar(0, 0, 0));
    outputImage(rightROI).setTo(cv::Scalar(0, 0, 0));

    return outputImage;
}
int GetPara(std::shared_ptr<ob::Pipeline> pipe)
{
    auto frameSet = pipe->waitForFrameset(100);
    if (!frameSet) {
        std::cerr << "GetPara: waitForFrameset timeout." << std::endl;
        return -1;
    }

    // Get the depth stream profile
    auto depthFrame = frameSet->getFrame(OB_FRAME_DEPTH);
    auto colorFrame = frameSet->getFrame(OB_FRAME_COLOR);
    if (!depthFrame || !colorFrame) {
        std::cerr << "GetPara: missing depth or color frame." << std::endl;
        return -1;
    }
    auto depthProfile = depthFrame->getStreamProfile();
    auto depthVideoProfile = depthProfile->as<ob::VideoStreamProfile>();

    // Get the color stream profile
    auto colorProfile = colorFrame->getStreamProfile();
    auto colorVideoProfile = colorProfile->as<ob::VideoStreamProfile>();

    // Get the depth intrinsic
    auto depthIntrinsic = depthVideoProfile->getIntrinsic();
    auto depthDistortion = depthVideoProfile->getDistortion();

    // Get the color intrinsic
    auto colorIntrinsic = colorVideoProfile->getIntrinsic();
    auto colorDistortion = colorVideoProfile->getDistortion();

    // Get the depth to color extrinsic
    auto depthToColorExtrinsic = depthVideoProfile->getExtrinsicTo(colorVideoProfile);

    return 0;
}
int SetPara(std::shared_ptr<ob::Device> device)
{

    //// Set Depth Exposure
    //device->setBoolProperty(OB_PROP_DEPTH_AUTO_EXPOSURE_BOOL, false);
    //device->setIntProperty(OB_PROP_DEPTH_EXPOSURE_INT, 1000);
    //int EXPOSURE=device->getIntProperty(OB_PROP_DEPTH_EXPOSURE_INT);

    //device->setIntProperty(OB_PROP_DEPTH_GAIN_INT, 10); 
    //int  Gain=device->getIntProperty(OB_PROP_DEPTH_GAIN_INT);

    ////获取和设置置信度
    //device->setIntProperty(OB_PROP_CONFIDENCE_STREAM_FILTER_THRESHOLD_INT, 204);
   // int Confidence= device->getIntProperty(OB_PROP_CONFIDENCE_STREAM_FILTER_THRESHOLD_INT);

    //float DepthUnit = device->getFloatProperty(OB_PROP_DEPTH_UNIT_FLEXIBLE_ADJUSTMENT_FLOAT);
    //435设置精度0.1mm
   /* device->setIntProperty(OB_PROP_DEPTH_PRECISION_LEVEL_INT, 3);
    int DepthUnit2 = device->getIntProperty(OB_PROP_DEPTH_PRECISION_LEVEL_INT);*/

    std::shared_ptr<ob::DeviceInfo> info = device->getDeviceInfo();
    const char* name = info->name();
    std::cout << "Camera Model Name: " << name << std::endl;
    const char* sn = info->serialNumber();
    std::cout << "Camera SN: " << sn << std::endl;


    std::string modelName(name);
    if (modelName.find("435") != std::string::npos) {
        std::cout << "Detected: Gemini 435 Series" << std::endl;
        device->setIntProperty(OB_PROP_DEPTH_PRECISION_LEVEL_INT, 3);
        int DepthUnit = device->getIntProperty(OB_PROP_DEPTH_PRECISION_LEVEL_INT);
    }
    else if (modelName.find("335") != std::string::npos) {
        std::cout << "Detected: Gemini 335 Series" << std::endl;
        device->setFloatProperty(OB_PROP_DEPTH_UNIT_FLEXIBLE_ADJUSTMENT_FLOAT, 0.1f);
    }

    return 0;
}