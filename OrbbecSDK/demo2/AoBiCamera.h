#pragma once
#include <libobsensor/ObSensor.hpp>
#include <iostream>
#include <opencv2/opencv.hpp>
class AoBiCamera
{
public:
	AoBiCamera();
	~AoBiCamera();

public:
	static AoBiCamera* getInstance();
	static void deleteInstance();

	int Init();
	int GetPara(std::shared_ptr<ob::Pipeline> pipe);
	int SetPara(std::shared_ptr<ob::Device> device);
	int GetFrame(std::string CameraIp,cv::Mat &RgbImg,cv::Mat &DepthImg);
	int CaptureAllDisparityModes(std::string CameraIp, const std::string& saveDir = ".");
	void startStream(std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes);
	void startOneStream(std::string CameraIp, std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes);
	void stopStream(std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes);
	void stopOneStream(std::string CameraIp, std::map<std::string, std::shared_ptr<ob::Pipeline>>& pipes);

	std::string CamList[3];
	std::string CamList1[3] = { "192.168.1.111","192.168.1.112","192.168.1.113" };
	std::string CamList2[3] = { "192.168.1.111","192.168.1.112","192.168.1.114" };
	double CamScaleFac[3] = {300/298.0,300/298.0,300/298.0};
	std::map <std::string, std::shared_ptr<ob::Pipeline>>  pipesIp;
	std::map<std::string, std::shared_ptr<ob::Device>> Devices;


private:
	static AoBiCamera* theSingleton; //���������ָ��
	int CameraCount = 3;

	std::shared_ptr<ob::Context> ctx_;
	std::shared_ptr<ob::FormatConvertFilter> formatConverter;

	void ClearResources();
};
