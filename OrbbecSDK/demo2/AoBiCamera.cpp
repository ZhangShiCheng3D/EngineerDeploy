#include "AoBiCamera.h"
#include <thread>

AoBiCamera* AoBiCamera::theSingleton = nullptr;//�����ǵĵ�������ָ���ʼ����
AoBiCamera::AoBiCamera()
{

}
AoBiCamera::~AoBiCamera()
{
	ClearResources();
}

AoBiCamera* AoBiCamera::getInstance()
{
	if (!theSingleton)
		theSingleton = new AoBiCamera();
	return theSingleton;
}
void AoBiCamera::deleteInstance()
{
	if (theSingleton)
	{
		delete theSingleton;
		theSingleton = nullptr;
	}
}

void AoBiCamera::ClearResources()
{
	for (auto& item : pipesIp) {
		try {
			item.second->stop();
		}
		catch (...) {
			// ignore
		}
	}
	pipesIp.clear();
	Devices.clear();
	formatConverter.reset();
	ctx_.reset();
}

int AoBiCamera::Init()
{
	ClearResources();
	ctx_ = std::make_shared<ob::Context>();

	const int maxRetries = 40; // ��� 40 �Σ��� 200ms ���ܹ� 8s
	for (int retry = 0; retry < maxRetries; ++retry) {
		std::shared_ptr<ob::DeviceList> devList;
		try {
			devList = ctx_->queryDeviceList();
		}
		catch (const ob::Error& e) {
			std::cerr << "queryDeviceList failed: " << e.getMessage() << std::endl;
			_sleep(200);
			continue;
		}
		int rawCount = devList->getCount();

		// �ֱ�����ƴ洢��֤ͨ�����豸
		std::map<std::string, std::shared_ptr<ob::Device>> candidateDevices;
		std::map<std::string, std::shared_ptr<ob::Pipeline>> candidatePipes;

		for (int i = 0; i < rawCount; i++) {
			try {
				std::string ip = devList->getIpAddress(i);
				if (ip.empty() || ip == "0.0.0.0") {
					continue;
				}

				auto dev = devList->getDevice(i);
				auto info = dev->getDeviceInfo();

				// ������Ҫ��һ������ƣ�����ͬ IP ��ͬ SN ��ֻ�����һ��
				if (candidateDevices.find(ip) != candidateDevices.end()) {
					// �Ѿ����ڣ����ж� SN ��ͬ SN ������һ�Σ����µ�ͨ��ǰ��洢��˳��
					auto oldInfo = candidateDevices[ip]->getDeviceInfo();
					std::string oldSn = oldInfo->serialNumber();
					std::string newSn = info->serialNumber();
					if (newSn != oldSn) {
						// SN ��ͬ��˵��һ���Ǿɵ��豸����һ�������豸��ͨ������ǰ�棬������µĸ��Ǿɵ�
						// ��Ϊ��ǰ���豸ͨ�������ͨ�ˣ����Ը��Ƶ�ǰ��
					}
					else {
						continue; // ͬ IP ͬ SN������һ��
					}
				}

				// �������豸��ʵ���У���ͨ������ Pipeline ��ȡ�� Profile ��֤
				auto testPipe = std::make_shared<ob::Pipeline>(dev);
				auto depthProfiles = testPipe->getStreamProfileList(OB_SENSOR_DEPTH);
				auto colorProfiles = testPipe->getStreamProfileList(OB_SENSOR_COLOR);

				candidateDevices[ip] = dev;
				candidatePipes[ip] = testPipe;

				std::cout << "Validated camera: " << info->name()
					<< " SN: " << info->serialNumber()
					<< " IP: " << ip << std::endl;
			}
			catch (const ob::Error& e) {
				std::cerr << "Device " << i << " validation failed: " << e.getMessage() << std::endl;
				continue;
			}
			catch (const std::exception& e) {
				std::cerr << "Device " << i << " validation failed: " << e.what() << std::endl;
				continue;
			}
		}

		if ((int)candidateDevices.size() >= CameraCount) {
			int inserted = 0;
			for (auto& kv : candidateDevices) {
				if (inserted >= CameraCount) break;
				const std::string& ip = kv.first;
				pipesIp.insert({ ip, candidatePipes[ip] });
				Devices.insert({ ip, kv.second });

				auto dev = kv.second;
				std::shared_ptr<ob::DeviceInfo> info = dev->getDeviceInfo();
				std::string modelName(info->name());
				if (modelName.find("435") != std::string::npos) {
					dev->setIntProperty(OB_PROP_DEPTH_PRECISION_LEVEL_INT, 3);
				}
				else if (modelName.find("335") != std::string::npos) {
					dev->setFloatProperty(OB_PROP_DEPTH_UNIT_FLEXIBLE_ADJUSTMENT_FLOAT, 0.1f);
				}
				inserted++;
			}

			formatConverter = std::make_shared<ob::FormatConvertFilter>();
			return 0;
		}

		std::cout << "Only " << candidateDevices.size() << " of " << CameraCount
			<< " cameras ready, retrying... (" << retry + 1 << "/" << maxRetries << ")" << std::endl;
		_sleep(200);
	}

	std::cerr << "Failed to initialize all cameras after retries." << std::endl;
	return -2;
}
int AoBiCamera::GetPara(std::shared_ptr<ob::Pipeline> pipe)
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
int AoBiCamera::SetPara(std::shared_ptr<ob::Device> device)
{
	// Set Depth Exposure
	device->setBoolProperty(OB_PROP_DEPTH_AUTO_EXPOSURE_BOOL, false);
	device->setIntProperty(OB_PROP_DEPTH_EXPOSURE_INT, 1000);
	int EXPOSURE = device->getIntProperty(OB_PROP_DEPTH_EXPOSURE_INT);

	device->setIntProperty(OB_PROP_DEPTH_GAIN_INT, 10);
	int  Gain = device->getIntProperty(OB_PROP_DEPTH_GAIN_INT);

	//��ȡ���������Ŷ�
	device->setIntProperty(OB_PROP_CONFIDENCE_STREAM_FILTER_THRESHOLD_INT, 204);
	int Confidence = device->getIntProperty(OB_PROP_CONFIDENCE_STREAM_FILTER_THRESHOLD_INT);

	return 0;
}
int AoBiCamera::GetFrame(std::string CameraIp, cv::Mat& RgbImg, cv::Mat& DepthImg)
{
	if (pipesIp.find(CameraIp) == pipesIp.end()) {
		std::cerr << "Pipeline not found for IP: " << CameraIp << std::endl;
		return -1;
	}

	while (true) {
		std::shared_ptr<ob::FrameSet> frameSet = pipesIp[CameraIp]->waitForFrameset(100);
		if (!frameSet) {
			continue;
		}
		auto depthFrameRaw = frameSet->getFrame(OB_FRAME_DEPTH);
		auto colorFrameRaw = frameSet->getFrame(OB_FRAME_COLOR);
		if (!depthFrameRaw || !colorFrameRaw) {
			continue;
		}
		auto depthFrame = depthFrameRaw->as<ob::DepthFrame>();
		auto colorFrame = colorFrameRaw->as<ob::ColorFrame>();

		if (colorFrame->format() != OB_FORMAT_RGB) {
			if (colorFrame->format() == OB_FORMAT_MJPG) {
				formatConverter->setFormatConvertType(FORMAT_MJPG_TO_RGB);
			}
			else if (colorFrame->format() == OB_FORMAT_UYVY) {
				formatConverter->setFormatConvertType(FORMAT_UYVY_TO_RGB);
			}
			else if (colorFrame->format() == OB_FORMAT_YUYV) {
				formatConverter->setFormatConvertType(FORMAT_YUYV_TO_RGB);
			}
			else {
				std::cout << "Color format is not support!" << std::endl;
				continue;
			}
			auto processed = formatConverter->process(colorFrame);
			if (!processed) continue;
			colorFrame = processed->as<ob::ColorFrame>();
		}
		// Processed the color frames to BGR format, use OpenCV to save to disk.
		formatConverter->setFormatConvertType(FORMAT_RGB_TO_BGR);
		auto processedBGR = formatConverter->process(colorFrame);
		if (!processedBGR) continue;
		colorFrame = processedBGR->as<ob::ColorFrame>();

		cv::Mat depthMat(depthFrame->height(), depthFrame->width(), CV_16UC1, depthFrame->data());
		cv::Mat ColorMat(colorFrame->height(), colorFrame->width(), CV_8UC3, colorFrame->data());
		// 深拷贝，避免调试断点期间 SDK 回收帧内存导致悬空
		DepthImg = depthMat.clone();
		RgbImg = ColorMat.clone();

		break;
	}
	return 0;
}
void AoBiCamera::startStream(std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes)
{
	for (auto& item : pipes) {
		std::string   deviceIp = item.first;
		auto& pipe = item.second;

		if (Devices.find(deviceIp) == Devices.end()) {
			std::cerr << "Device info not found for IP: " << deviceIp << std::endl;
			continue;
		}

		std::shared_ptr<ob::DeviceInfo> info = Devices[deviceIp]->getDeviceInfo();
		const char* name = info->name();
		std::string modelName(name);
		if (modelName.find("435") != std::string::npos) {
			// config to enable depth and color streams
			std::shared_ptr<ob::Config> config = std::make_shared<ob::Config>();
			/*config->enableStream(OB_STREAM_COLOR);
			config->enableStream(OB_STREAM_DEPTH);*/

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

			config->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE);

			 config->setAlignMode(ALIGN_D2C_HW_MODE);
			//config->setAlignMode(ALIGN_D2C_SW_MODE);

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

			auto colorProfiles = pipe->getStreamProfileList(OB_SENSOR_COLOR);
			std::shared_ptr<ob::VideoStreamProfile> colorProfile = nullptr;
			try
			{
				colorProfile = colorProfiles->getVideoStreamProfile(640, 400, OB_FORMAT_MJPG, 10);
			}
			catch (const std::exception&)
			{
				colorProfile = std::const_pointer_cast<ob::StreamProfile>(colorProfiles->getProfile(OB_PROFILE_DEFAULT))->as<ob::VideoStreamProfile>();
			}
			config->enableStream(colorProfile);

			config->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE);

			config->setAlignMode(ALIGN_D2C_HW_MODE);
			//config->setAlignMode(ALIGN_D2C_SW_MODE);


			// start pipeline and pass the callback function to receive the frames
		  /*  pipe->start(config, [deviceIp](std::shared_ptr<ob::FrameSet> frameSet) {
				std::lock_guard<std::mutex> lock(framesetMutex);
				framesets[deviceIp] = frameSet;
				});*/
			pipe->start(config);
		}
		else {
			printf("δ�ҵ�ƥ����������");
		}

	}
}
void AoBiCamera::startOneStream(std::string CameraIp, std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes)
{
	for (auto& item : pipes) {
		std::string   deviceIp = item.first;
		auto& pipe = item.second;
		if (CameraIp == deviceIp) {

			// config to enable depth and color streams
			std::shared_ptr<ob::Config> config = std::make_shared<ob::Config>();
			config->enableStream(OB_STREAM_COLOR);
			config->enableStream(OB_STREAM_DEPTH);

			// Set the frame aggregate output mode to all type frame require.
			config->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE);

			config->setAlignMode(ALIGN_D2C_HW_MODE);

			// start pipeline and pass the callback function to receive the frames
		  /*  pipe->start(config, [deviceIp](std::shared_ptr<ob::FrameSet> frameSet) {
				std::lock_guard<std::mutex> lock(framesetMutex);
				framesets[deviceIp] = frameSet;
				});*/
			pipe->start(config);
		}
	}
}
void AoBiCamera::stopStream(std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes)
{
	for (auto& item : pipes) {
		auto& pipe = item.second;
		pipe->stop();
	}

	//for (size_t i = 0; i < 3; i++)
	//{
	///*	pipesIp[AoBiCamera::getInstance()->CamList[i]]->res*/
	//	Devices[AoBiCamera::getInstance()->CamList[i]]->reboot();
	//}
}
void AoBiCamera::stopOneStream(std::string CameraIp, std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes)
{
	for (auto& item : pipes) {
		std::string   deviceIp = item.first;
		auto& pipe = item.second;
		if (CameraIp == deviceIp) {
			pipe->stop();
		}
	}
}

int AoBiCamera::CaptureAllDisparityModes(std::string CameraIp, const std::string& saveDir)
{
	if (Devices.find(CameraIp) == Devices.end()) {
		std::cerr << "Device not found for IP: " << CameraIp << std::endl;
		return -1;
	}

	auto originalDevice = Devices[CameraIp];

	// 检查是否支持 depth work mode 切换
	if (!originalDevice->isPropertySupported(OB_STRUCT_CURRENT_DEPTH_ALG_MODE, OB_PERMISSION_READ_WRITE)) {
		std::cerr << "Device does not support depth work mode switching." << std::endl;
		return -1;
	}

	auto depthModeList = originalDevice->getDepthWorkModeList();
	uint32_t modeCount = depthModeList->getCount();
	if (modeCount == 0) {
		std::cerr << "No depth work modes available." << std::endl;
		return -1;
	}

	std::cout << "Found " << modeCount << " depth work modes." << std::endl;

	// 记录原始 mode，以便最后恢复
	auto originalMode = originalDevice->getCurrentDepthWorkMode();
	std::string sn;

	for (uint32_t i = 0; i < modeCount; ++i) {
		auto mode = (*depthModeList)[i];
		std::string modeName = mode.name;
		std::cout << "[" << i + 1 << "/" << modeCount << "] Switching to mode: " << modeName << std::endl;

		// 在当前设备上切换 mode（之后需要 reboot）
		originalDevice->switchDepthWorkMode(modeName.c_str());

		// 记录 SN，关闭当前 pipeline
		auto deviceInfo = originalDevice->getDeviceInfo();
		sn = deviceInfo->serialNumber();

		if (pipesIp.find(CameraIp) != pipesIp.end() && pipesIp[CameraIp]) {
			try {
				pipesIp[CameraIp]->stop();
			}
			catch (...) {}
			pipesIp[CameraIp].reset();
		}

		// 重启设备
		std::cout << "  Rebooting device..." << std::endl;
		try {
			originalDevice->reboot();
		}
		catch (const ob::Error& e) {
			std::cerr << "  Reboot failed: " << e.getMessage() << std::endl;
		}
		originalDevice.reset();

		// 等待设备重新上线
		std::shared_ptr<ob::Device> newDevice = nullptr;
		for (int retry = 0; retry < 40; ++retry) {
			_sleep(500);
			try {
				auto devList = ctx_->queryDeviceList();
				for (uint32_t j = 0; j < devList->getCount(); ++j) {
					try {
						auto tmpDev = devList->getDevice(j);
						if (tmpDev->getDeviceInfo()->serialNumber() == sn) {
							newDevice = tmpDev;
							break;
						}
					}
					catch (...) {}
				}
			}
			catch (...) {}
			if (newDevice) {
				std::cout << "  Device reconnected after reboot." << std::endl;
				break;
			}
		}

		if (!newDevice) {
			std::cerr << "Failed to reopen device with SN: " << sn << " after reboot." << std::endl;
			return -1;
		}

		// 关闭硬件 disparity->depth，确保输出视差图
		if (newDevice->isPropertySupported(OB_PROP_DISPARITY_TO_DEPTH_BOOL, OB_PERMISSION_WRITE)) {
			newDevice->setBoolProperty(OB_PROP_DISPARITY_TO_DEPTH_BOOL, false);
			std::cout << "  Hardware D2D disabled, expect disparity output." << std::endl;
		}

		// 创建 pipeline 并只开启深度流
		auto pipe = std::make_shared<ob::Pipeline>(newDevice);
		std::shared_ptr<ob::Config> config = std::make_shared<ob::Config>();

		std::shared_ptr<ob::VideoStreamProfile> depthProfile = nullptr;
		try {
			auto depthProfiles = pipe->getStreamProfileList(OB_SENSOR_DEPTH);
			depthProfile = depthProfiles->getProfile(OB_PROFILE_DEFAULT)->as<ob::VideoStreamProfile>();
		}
		catch (const std::exception& e) {
			std::cerr << "  Failed to get default depth profile: " << e.what() << std::endl;
			Devices[CameraIp] = newDevice;
			continue;
		}

		config->enableStream(depthProfile);
		config->setFrameAggregateOutputMode(OB_FRAME_AGGREGATE_OUTPUT_ALL_TYPE_FRAME_REQUIRE);

		try {
			pipe->start(config);
		}
		catch (const ob::Error& e) {
			std::cerr << "  Failed to start pipeline: " << e.getMessage() << std::endl;
			Devices[CameraIp] = newDevice;
			continue;
		}

		// 丢弃前 10 帧，等待数据稳定
		for (int f = 0; f < 10; ++f) {
			auto fs = pipe->waitForFrameset(100);
		}

		// 获取一帧视差图
		auto frameSet = pipe->waitForFrameset(1000);
		if (!frameSet) {
			std::cerr << "  Failed to get frame for mode: " << modeName << std::endl;
			pipe->stop();
			Devices[CameraIp] = newDevice;
			continue;
		}

		auto depthFrame = frameSet->getFrame(OB_FRAME_DEPTH)->as<ob::DepthFrame>();
		if (!depthFrame) {
			std::cerr << "  No depth frame for mode: " << modeName << std::endl;
			pipe->stop();
			Devices[CameraIp] = newDevice;
			continue;
		}

		// 检查 pixel type（视差图应为 OB_PIXEL_DISPARITY）
		OBPixelType pixelType = depthFrame->getPixelType();
		std::cout << "  Frame format: " << depthFrame->getFormat() << ", pixel type: " << pixelType
			<< " (disparity=" << OB_PIXEL_DISPARITY << ", depth=" << OB_PIXEL_DEPTH << ")" << std::endl;

		// 保存为 16-bit PNG，文件名使用 modeName（替换非法字符）
		cv::Mat dispMat(depthFrame->height(), depthFrame->width(), CV_16UC1, depthFrame->data());
		cv::Mat dispMatClone = dispMat.clone(); // 深拷贝，避免调试断点期间 SDK 回收帧内存
		std::string safeName = modeName;
		for (auto& c : safeName) {
			if (c == ' ' || c == '\\' || c == '/' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|')
				c = '_';
		}
		std::string filename = saveDir + "/" + safeName + ".png";

		std::vector<int> params;
		params.push_back(cv::IMWRITE_PNG_COMPRESSION);
		params.push_back(0);
		if (!cv::imwrite(filename, dispMatClone, params)) {
			std::cerr << "  Failed to save image: " << filename << std::endl;
		}
		else {
			std::cout << "  Saved disparity image: " << filename << std::endl;
		}

		pipe->stop();

		// 更新成员，供下一轮使用
		Devices[CameraIp] = newDevice;
		pipesIp[CameraIp] = pipe;
		originalDevice = newDevice;
	}

	// 恢复原始 depth work mode
	std::cout << "Restoring original depth work mode: " << originalMode.name << std::endl;
	originalDevice = Devices[CameraIp];
	if (originalDevice) {
		originalDevice->switchDepthWorkMode(originalMode.name);
	}

	// 恢复原始 mode 后同样需要 reboot
	if (pipesIp.find(CameraIp) != pipesIp.end() && pipesIp[CameraIp]) {
		try {
			pipesIp[CameraIp]->stop();
		}
		catch (...) {}
		pipesIp[CameraIp].reset();
	}

	if (originalDevice) {
		std::cout << "  Rebooting device to restore original mode..." << std::endl;
		try {
			originalDevice->reboot();
		}
		catch (...) {}
		originalDevice.reset();
	}

	// 等待设备重新上线
	std::shared_ptr<ob::Device> restoredDevice = nullptr;
	for (int retry = 0; retry < 40; ++retry) {
		_sleep(500);
		try {
			auto devList = ctx_->queryDeviceList();
			for (uint32_t j = 0; j < devList->getCount(); ++j) {
				try {
					auto tmpDev = devList->getDevice(j);
					if (tmpDev->getDeviceInfo()->serialNumber() == sn) {
						restoredDevice = tmpDev;
						break;
					}
				}
				catch (...) {}
			}
		}
		catch (...) {}
		if (restoredDevice) {
			std::cout << "  Device reconnected after restoring original mode." << std::endl;
			break;
		}
	}

	if (restoredDevice) {
		Devices[CameraIp] = restoredDevice;
		pipesIp[CameraIp] = std::make_shared<ob::Pipeline>(restoredDevice);
	}
	else {
		std::cerr << "Failed to restore device with SN: " << sn << std::endl;
	}

	std::cout << "Capture all disparity modes done." << std::endl;
	return 0;
}
