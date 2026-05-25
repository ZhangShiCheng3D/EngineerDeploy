// 注意：本文件已转为 UTF-8 with BOM 编码，避免 MSVC 中文解析错误
#include <libobsensor/ObSensor.hpp>
#include <iostream>
#include <cmath>
#include <map>
#include <memory>

std::map<std::string, std::shared_ptr<ob::Device>> Devices;

void verifyDepthCoordinateSystem(const std::string& targetIp) {
    if (Devices.count(targetIp) == 0) {
        std::cerr << "[Verify] Device not found for IP: " << targetIp << std::endl;
        return;
    }

    auto device = Devices[targetIp];

    std::cout << "\n========== Verifying Depth Coordinate System ==========" << std::endl;

    std::shared_ptr<ob::Pipeline> pipe = nullptr;
    try {
        pipe = std::make_shared<ob::Pipeline>(device);
        auto config = std::make_shared<ob::Config>();

        // helper：优先请求 1280x800，失败则回退到 default 并告警
        auto tryGetProfile = [&](OBSensorType type, int w, int h, OBFormat fmt, int fps) -> std::shared_ptr<ob::VideoStreamProfile> {
            auto profiles = pipe->getStreamProfileList(type);
            try {
                return profiles->getVideoStreamProfile(w, h, fmt, fps);
            }
            catch (const std::exception&) {
                auto fallback = std::const_pointer_cast<ob::StreamProfile>(profiles->getProfile(OB_PROFILE_DEFAULT))->as<ob::VideoStreamProfile>();
                std::cerr << "[Verify] Warning: Failed to get " << w << "x" << h
                          << " for sensor " << type << ", fallback to default "
                          << fallback->width() << "x" << fallback->height() << std::endl;
                return fallback;
            }
        };

        auto dp = tryGetProfile(OB_SENSOR_DEPTH,    1280, 800, OB_FORMAT_Y16, 10);
        auto lp = tryGetProfile(OB_SENSOR_IR_LEFT,  1280, 800, OB_FORMAT_Y8,  10);
        auto rp = tryGetProfile(OB_SENSOR_IR_RIGHT, 1280, 800, OB_FORMAT_Y8,  10);
        auto cp = tryGetProfile(OB_SENSOR_COLOR,    1280, 800, OB_FORMAT_MJPG, 10);

        std::cout << "[Verify] Enabled profiles:" << std::endl;
        std::cout << "  Depth : " << dp->width() << "x" << dp->height() << " fmt=" << dp->getFormat() << " fps=" << dp->fps() << std::endl;
        std::cout << "  LeftIR: " << lp->width() << "x" << lp->height() << " fmt=" << lp->getFormat() << " fps=" << lp->fps() << std::endl;
        std::cout << "  RightIR:" << rp->width() << "x" << rp->height() << " fmt=" << rp->getFormat() << " fps=" << rp->fps() << std::endl;
        std::cout << "  Color : " << cp->width() << "x" << cp->height() << " fmt=" << cp->getFormat() << " fps=" << cp->fps() << std::endl;

        config->enableStream(dp);
        config->enableStream(lp);
        config->enableStream(rp);
        config->enableStream(cp);
        config->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE);
        pipe->start(config);
    }
    catch (const std::exception& e) {
        std::cerr << "[Verify] Failed to start pipeline: " << e.what() << std::endl;
        return;
    }

    for (int f = 0; f < 10; ++f) pipe->waitForFrameset(100);

    auto fs = pipe->waitForFrameset(1000);
    if (!fs) {
        std::cerr << "[Verify] Failed to get frameset." << std::endl;
        pipe->stop();
        return;
    }

    auto depthFrameRaw = fs->getFrame(OB_FRAME_DEPTH);
    auto leftFrameRaw  = fs->getFrame(OB_FRAME_IR_LEFT);
    auto rightFrameRaw = fs->getFrame(OB_FRAME_IR_RIGHT);
    auto colorFrameRaw = fs->getFrame(OB_FRAME_COLOR);
    if (!depthFrameRaw || !leftFrameRaw || !rightFrameRaw) {
        std::cerr << "[Verify] Missing required frames." << std::endl;
        pipe->stop();
        return;
    }
    auto depthFrame = depthFrameRaw->as<ob::DepthFrame>();
    auto leftFrame  = leftFrameRaw->as<ob::VideoFrame>();
    auto rightFrame = rightFrameRaw->as<ob::VideoFrame>();
    auto colorFrame = colorFrameRaw ? colorFrameRaw->as<ob::VideoFrame>() : nullptr;

    auto di = depthFrame->getStreamProfile()->as<ob::VideoStreamProfile>()->getIntrinsic();
    auto li = leftFrame->getStreamProfile()->as<ob::VideoStreamProfile>()->getIntrinsic();
    auto ri = rightFrame->getStreamProfile()->as<ob::VideoStreamProfile>()->getIntrinsic();

    std::cout << "\nIntrinsics comparison:" << std::endl;
    std::cout << "  Depth  : fx=" << di.fx << " fy=" << di.fy << " cx=" << di.cx << " cy=" << di.cy << std::endl;
    std::cout << "  LeftIR : fx=" << li.fx << " fy=" << li.fy << " cx=" << li.cx << " cy=" << li.cy << std::endl;
    std::cout << "  RightIR: fx=" << ri.fx << " fy=" << ri.fy << " cx=" << ri.cx << " cy=" << ri.cy << std::endl;

    if (colorFrame) {
        auto ci = colorFrame->getStreamProfile()->as<ob::VideoStreamProfile>()->getIntrinsic();
        std::cout << "  Color  : fx=" << ci.fx << " fy=" << ci.fy << " cx=" << ci.cx << " cy=" << ci.cy << std::endl;
    }

    auto extrinsicDL = depthFrame->getStreamProfile()->as<ob::VideoStreamProfile>()->getExtrinsicTo(leftFrame->getStreamProfile());
    auto extrinsicDR = depthFrame->getStreamProfile()->as<ob::VideoStreamProfile>()->getExtrinsicTo(rightFrame->getStreamProfile());

    std::cout << "\nExtrinsics (translation vector):" << std::endl;
    std::cout << "  Depth -> LeftIR : [" << extrinsicDL.trans[0] << ", " << extrinsicDL.trans[1] << ", " << extrinsicDL.trans[2] << "]" << std::endl;
    std::cout << "  Depth -> RightIR: [" << extrinsicDR.trans[0] << ", " << extrinsicDR.trans[1] << ", " << extrinsicDR.trans[2] << "]" << std::endl;

    // 左目到右目的齐次变换矩阵
    auto extrinsicLR = leftFrame->getStreamProfile()->as<ob::VideoStreamProfile>()->getExtrinsicTo(rightFrame->getStreamProfile());
    std::cout << "\nLeftIR -> RightIR Homogeneous Transformation Matrix (4x4):" << std::endl;
    std::cout << "    [" << extrinsicLR.rot[0] << ", " << extrinsicLR.rot[1] << ", " << extrinsicLR.rot[2] << ", " << extrinsicLR.trans[0] << "]" << std::endl;
    std::cout << "    [" << extrinsicLR.rot[3] << ", " << extrinsicLR.rot[4] << ", " << extrinsicLR.rot[5] << ", " << extrinsicLR.trans[1] << "]" << std::endl;
    std::cout << "    [" << extrinsicLR.rot[6] << ", " << extrinsicLR.rot[7] << ", " << extrinsicLR.rot[8] << ", " << extrinsicLR.trans[2] << "]" << std::endl;
    std::cout << "    [0, 0, 0, 1]" << std::endl;

    if (colorFrame) {
        auto extrinsicDC = depthFrame->getStreamProfile()->as<ob::VideoStreamProfile>()->getExtrinsicTo(colorFrame->getStreamProfile());
        auto extrinsicCD = colorFrame->getStreamProfile()->as<ob::VideoStreamProfile>()->getExtrinsicTo(depthFrame->getStreamProfile());

        std::cout << "\nDepth <-> Color Extrinsics:" << std::endl;
        std::cout << "  Depth -> Color rotation:" << std::endl;
        std::cout << "    [" << extrinsicDC.rot[0] << ", " << extrinsicDC.rot[1] << ", " << extrinsicDC.rot[2] << "]" << std::endl;
        std::cout << "    [" << extrinsicDC.rot[3] << ", " << extrinsicDC.rot[4] << ", " << extrinsicDC.rot[5] << "]" << std::endl;
        std::cout << "    [" << extrinsicDC.rot[6] << ", " << extrinsicDC.rot[7] << ", " << extrinsicDC.rot[8] << "]" << std::endl;
        std::cout << "  Depth -> Color translation: [" << extrinsicDC.trans[0] << ", " << extrinsicDC.trans[1] << ", " << extrinsicDC.trans[2] << "]" << std::endl;
        std::cout << "  Color -> Depth rotation:" << std::endl;
        std::cout << "    [" << extrinsicCD.rot[0] << ", " << extrinsicCD.rot[1] << ", " << extrinsicCD.rot[2] << "]" << std::endl;
        std::cout << "    [" << extrinsicCD.rot[3] << ", " << extrinsicCD.rot[4] << ", " << extrinsicCD.rot[5] << "]" << std::endl;
        std::cout << "    [" << extrinsicCD.rot[6] << ", " << extrinsicCD.rot[7] << ", " << extrinsicCD.rot[8] << "]" << std::endl;
        std::cout << "  Color -> Depth translation: [" << extrinsicCD.trans[0] << ", " << extrinsicCD.trans[1] << ", " << extrinsicCD.trans[2] << "]" << std::endl;
    }

    auto sameIntrinsic = [](const OBCameraIntrinsic& a, const OBCameraIntrinsic& b) -> bool {
        return std::abs(a.fx - b.fx) < 0.01f && std::abs(a.fy - b.fy) < 0.01f
            && std::abs(a.cx - b.cx) < 0.01f && std::abs(a.cy - b.cy) < 0.01f;
    };
    auto nearZero = [](float v) -> bool { return std::abs(v) < 0.001f; };

    bool depthMatchLeft  = sameIntrinsic(di, li);
    bool depthMatchRight = sameIntrinsic(di, ri);
    bool transDLNearZero = nearZero(extrinsicDL.trans[0]) && nearZero(extrinsicDL.trans[1]) && nearZero(extrinsicDL.trans[2]);
    bool transDRNearZero = nearZero(extrinsicDR.trans[0]) && nearZero(extrinsicDR.trans[1]) && nearZero(extrinsicDR.trans[2]);

    std::cout << "\nConclusion:" << std::endl;
    if (depthMatchLeft && transDLNearZero) {
        std::cout << "  >>> Depth is in LEFT IR coordinate system." << std::endl;
    }
    else if (depthMatchRight && transDRNearZero) {
        std::cout << "  >>> Depth is in RIGHT IR coordinate system." << std::endl;
    }
    else if (depthMatchLeft && !transDLNearZero) {
        std::cout << "  >>> Depth shares LeftIR intrinsics but has non-zero extrinsic." << std::endl;
    }
    else if (depthMatchRight && !transDRNearZero) {
        std::cout << "  >>> Depth shares RightIR intrinsics but has non-zero extrinsic." << std::endl;
    }
    else {
        std::cout << "  >>> Depth has its own independent coordinate system." << std::endl;
    }
    std::cout << "=========================================================\n" << std::endl;

    pipe->stop();
}

int main() {
    ob::Context ctx;
    int devCount = 0;
    std::shared_ptr<ob::DeviceList> devList;

    int ii = 0;
    while (devCount <= 0) {
        devList = ctx.queryDeviceList();
        devCount = devList->getCount();
        _sleep(100);
        ii++;
        if (ii > 20) {
            printf("未找到相机！\n");
            return -1;
        }
    }

    for (int i = 0; i < devCount; i++) {
        auto dev = devList->getDevice(i);
        auto IpAdr = devList->getIpAddress(i);
        Devices.insert({ IpAdr, dev });
    }

    std::string Target_Ip = "192.168.1.113";
    if (Devices.count(Target_Ip) == 0) {
        printf("未找到目标相机！\n");
        return -2;
    }

    verifyDepthCoordinateSystem(Target_Ip);
    return 0;
}
