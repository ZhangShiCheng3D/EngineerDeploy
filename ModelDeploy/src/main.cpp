#include "stereo_camera.h"
#include "pointcloud_utils.h"
#include "gui_viewer.h"
#include "ff_stereo_engine.h"
#include <opencv2/opencv.hpp>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <chrono>
#include <iomanip>
#include <sstream>
#include <cctype>

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <conio.h>
#else
#include <termios.h>
#include <unistd.h>
#endif

using namespace model_deploy;
using namespace ff_stereo;

// Load intrinsics from file
CameraIntrinsics loadIntrinsics(const std::string& path) {
    CameraIntrinsics intrinsics;
    std::ifstream file(path);
    if (!file.is_open()) {
        std::cerr << "Warning: Could not open intrinsics file: " << path << std::endl;
        return intrinsics;
    }

    file >> intrinsics.fx >> intrinsics.fy >> intrinsics.cx >> intrinsics.cy;
    file >> intrinsics.baseline;
    file.close();

    std::cout << "Loaded intrinsics:" << std::endl;
    std::cout << "  fx=" << intrinsics.fx << ", fy=" << intrinsics.fy;
    std::cout << ", cx=" << intrinsics.cx << ", cy=" << intrinsics.cy << std::endl;
    std::cout << "  baseline=" << intrinsics.baseline << "m" << std::endl;

    return intrinsics;
}

// Run benchmark
void runBenchmark(FastFoundationStereoEngine& engine,
                  const cv::Mat& left, const cv::Mat& right,
                  int iterations) {
    std::cout << std::endl;
    std::cout << "========== Benchmark Mode ==========" << std::endl;
    std::cout << "Running " << iterations << " iterations..." << std::endl;

    std::vector<float> times;
    times.reserve(iterations);

    StereoResult result;
    for (int i = 0; i < iterations; ++i) {
        auto start = std::chrono::high_resolution_clock::now();
        engine.infer(left, right, result);
        auto end = std::chrono::high_resolution_clock::now();

        float ms = std::chrono::duration<float, std::milli>(end - start).count();
        times.push_back(ms);

        if ((i + 1) % 10 == 0 || i == iterations - 1) {
            std::cout << "  Progress: " << (i + 1) << "/" << iterations << std::endl;
        }
    }

    float sum = 0.0f, min_time = times[0], max_time = times[0];
    for (float t : times) {
        sum += t;
        min_time = std::min(min_time, t);
        max_time = std::max(max_time, t);
    }
    float mean = sum / iterations;

    float sq_sum = 0.0f;
    for (float t : times) {
        sq_sum += (t - mean) * (t - mean);
    }
    float std_dev = std::sqrt(sq_sum / iterations);

    std::sort(times.begin(), times.end());
    float p50 = times[iterations / 2];
    float p90 = times[static_cast<int>(iterations * 0.9)];
    float p99 = times[static_cast<int>(iterations * 0.99)];

    std::cout << std::endl;
    std::cout << "Results:" << std::endl;
    std::cout << "  Mean:   " << std::fixed << std::setprecision(2) << mean << " ms (" << (1000.0f / mean) << " FPS)" << std::endl;
    std::cout << "  Median: " << p50 << " ms" << std::endl;
    std::cout << "  Min:    " << min_time << " ms" << std::endl;
    std::cout << "  Max:    " << max_time << " ms" << std::endl;
    std::cout << "  Std:    " << std_dev << " ms" << std::endl;
    std::cout << "  P90:    " << p90 << " ms" << std::endl;
    std::cout << "  P99:    " << p99 << " ms" << std::endl;
    std::cout << "===================================" << std::endl;
}

// Capture and process a single frame (save to disk)
bool captureAndProcess(StereoCamera& camera,
                       FastFoundationStereoEngine& engine,
                       const CameraIntrinsics& intrinsics,
                       const std::string& output_dir,
                       int capture_index) {

    std::cout << std::endl;
    std::cout << "[Capture " << capture_index << "] Grabbing stereo frame..." << std::endl;

    auto stereoFrame = camera.captureStereoFrame(3000);
    if (!stereoFrame.valid) {
        std::cerr << "[Error] Failed to capture stereo frame" << std::endl;
        return false;
    }

    std::cout << "  Timestamp: " << stereoFrame.timestamp_us << " us" << std::endl;
    std::cout << "  Resolution: " << stereoFrame.left.cols << "x" << stereoFrame.left.rows << std::endl;

    std::cout << "  Running inference..." << std::endl;
    StereoResult result;
    bool has_intrinsics = intrinsics.valid();
    bool success = engine.infer(stereoFrame.left, stereoFrame.right, result, has_intrinsics, intrinsics);

    if (!success) {
        std::cerr << "[Error] Inference failed" << std::endl;
        return false;
    }

    const auto& timing = engine.getLastTiming();
    std::cout << "  Inference complete:" << std::endl;
    std::cout << "    Preprocess:  " << timing.preprocess_ms << " ms" << std::endl;
    std::cout << "    Feature:     " << timing.feature_extract_ms << " ms" << std::endl;
    std::cout << "    GWC Volume:  " << timing.gwc_volume_ms << " ms" << std::endl;
    std::cout << "    Postprocess: " << timing.post_process_ms << " ms" << std::endl;
    std::cout << "    Total:       " << timing.total_ms << " ms" << std::endl;

    CreateDirectoryA(output_dir.c_str(), nullptr);

    std::stringstream ss;
    ss << output_dir << "/capture_" << std::setfill('0') << std::setw(4) << capture_index;
    std::string prefix = ss.str();

    saveDisparityVisualization(result.disparity, prefix + "_disparity.png");

    if (has_intrinsics && !result.depth.empty()) {
        cv::FileStorage fs_depth(prefix + "_depth.yml", cv::FileStorage::WRITE);
        fs_depth << "depth" << result.depth;
        fs_depth.release();

        if (!result.pointcloud.empty()) {
            savePointCloudPLY(result.pointcloud, stereoFrame.left, prefix + "_pointcloud.ply");
        }
    }

    cv::imwrite(prefix + "_left.png", stereoFrame.left);
    cv::imwrite(prefix + "_right.png", stereoFrame.right);

    std::cout << "[Capture " << capture_index << "] Results saved to " << prefix << "_*" << std::endl;
    return true;
}

// --- GUI Mode ---

int guiMode(StereoCamera& camera,
            FastFoundationStereoEngine& engine,
            const CameraIntrinsics& intrinsics,
            const Arguments& args) {

    GUIOrchestrator gui;
    if (!gui.initialize(camera.getResolution())) {
        std::cerr << "Failed to initialize GUI" << std::endl;
        return 1;
    }

    bool has_intrinsics = intrinsics.valid();
    int capture_count = 0;
    bool running = true;

    auto last_frame_time = std::chrono::steady_clock::now();
    float fps = 0.0f;

    std::cout << std::endl;
    std::cout << "GUI mode active. Auto-capturing..." << std::endl;
    std::cout << "  [Space]  Toggle continuous capture" << std::endl;
    std::cout << "  [S]      Save current frame to disk" << std::endl;
    std::cout << "  [Q/Esc]  Quit" << std::endl;
    std::cout << std::endl;

    // Auto-start continuous capture
    gui.setContinuousMode(true);

    while (running && gui.allWindowsOpen()) {
        bool should_capture = gui.isContinuousMode() || gui.isPendingCapture();

        if (should_capture) {
            gui.setPendingCapture(false);

            auto frame = camera.captureStereoFrame(100);
            if (frame.valid) {
                StereoResult result;
                bool ok = engine.infer(frame.left, frame.right, result,
                                       has_intrinsics, intrinsics);
                if (ok) {
                    cv::Mat gray;
                    cv::cvtColor(frame.left, gray, cv::COLOR_BGR2GRAY);

                    gui.update(frame.left, frame.right,
                               result.disparity, result.pointcloud, gray);

                    auto now = std::chrono::steady_clock::now();
                    float dt = std::chrono::duration<float>(now - last_frame_time).count();
                    last_frame_time = now;
                    if (dt > 0) fps = fps * 0.9f + (1.0f / dt) * 0.1f;

                    capture_count++;
                    const auto& t = engine.getLastTiming();
                    std::cout << "[#" << capture_count << "] "
                              << t.total_ms << "ms"
                              << " FPS: " << std::fixed << std::setprecision(1) << fps
                              << std::endl;
                }
            } else {
                // Camera timeout in continuous mode
                #ifdef _WIN32
                Sleep(10);
                #else
                usleep(10000);
                #endif
            }
        }

        // Process keyboard
        int key = gui.processEvents();
        switch (key) {
            case ' ':
                gui.setContinuousMode(!gui.isContinuousMode());
                std::cout << "Continuous mode: "
                          << (gui.isContinuousMode() ? "ON" : "OFF") << std::endl;
                break;
            case 'c':
            case 'C':
                gui.setPendingCapture(true);
                break;
            case 's':
            case 'S':
                gui.saveCurrent(args.output_dir, capture_count + 1);
                break;
            case 'q':
            case 'Q':
            case 27:  // ESC
                running = false;
                break;
            default:
                break;
        }
    }

    gui.close();
    std::cout << std::endl;
    std::cout << "Done! Captured " << capture_count << " frame(s)." << std::endl;
    return 0;
}

// --- Headless Mode (original interactive CLI) ---

int headlessMode(StereoCamera& camera,
                 FastFoundationStereoEngine& engine,
                 const CameraIntrinsics& intrinsics,
                 const Arguments& args) {

    // Continuous capture mode
    if (args.continuous) {
        std::cout << std::endl;
        std::cout << "Continuous capture mode. Saving each frame to " << args.output_dir << std::endl;
        std::cout << "Press Ctrl+C to stop." << std::endl;
        int cnt = 0;
        while (true) {
            ++cnt;
            std::cout << std::endl << "--- Frame " << cnt << " ---" << std::endl;
            if (!captureAndProcess(camera, engine, intrinsics, args.output_dir, cnt)) {
                std::cerr << "Capture failed, retrying..." << std::endl;
                Sleep(100);
            }
        }
        return 0;
    }

    // Benchmark mode
    if (args.benchmark_iters > 0) {
        std::cout << std::endl;
        std::cout << "Preparing benchmark..." << std::endl;
        auto frame = camera.captureStereoFrame(3000);
        if (!frame.valid) {
            std::cerr << "Error: Failed to capture frame for benchmark" << std::endl;
            return 1;
        }
        runBenchmark(engine, frame.left, frame.right, args.benchmark_iters);
        return 0;
    }

    std::cout << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << "Interactive Mode Ready!" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;
    std::cout << "Commands:" << std::endl;
    std::cout << "  c - Capture stereo frame and save point cloud" << std::endl;
    std::cout << "  b - Run benchmark (50 iterations)" << std::endl;
    std::cout << "  q - Quit" << std::endl;
    std::cout << std::endl;

    int capture_count = 0;
    bool running = true;

    while (running) {
        std::cout << "Enter command [c/b/q]: ";
        std::string cmd;
        std::cin >> cmd;

        if (cmd.empty()) continue;

        char c = std::tolower(cmd[0]);
        switch (c) {
            case 'c':
                ++capture_count;
                captureAndProcess(camera, engine, intrinsics, args.output_dir, capture_count);
                break;
            case 'b': {
                auto frame = camera.captureStereoFrame(3000);
                if (frame.valid) {
                    runBenchmark(engine, frame.left, frame.right, 50);
                } else {
                    std::cerr << "[Error] Failed to capture frame for benchmark" << std::endl;
                }
                break;
            }
            case 'q':
            case 'x':
                std::cout << "Shutting down..." << std::endl;
                running = false;
                break;
            default:
                std::cout << "Unknown command: '" << c << "'" << std::endl;
                std::cout << "Valid commands: c (capture), b (benchmark), q (quit)" << std::endl;
                break;
        }
    }

    std::cout << std::endl;
    std::cout << "Done! Captured " << capture_count << " frame(s)." << std::endl;
    return 0;
}

// --- Main ---

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    Arguments args;
    if (!args.parse(argc, argv)) {
        printUsage(argv[0]);
        return 1;
    }

    std::cout << "========================================" << std::endl;
    std::cout << "ModelDeploy - Stereo Point Cloud Capture" << std::endl;
    std::cout << "========================================" << std::endl;
    std::cout << std::endl;

    // Initialize camera
    std::cout << std::endl;
    StereoCamera camera;
    if (!camera.initialize(args.camera_width, args.camera_height, args.camera_fps)) {
        std::cerr << "Error: Failed to initialize camera" << std::endl;
        return 1;
    }

    camera.warmup(args.warmup_iters);

    // Load intrinsics: explicit file first, camera as fallback
    CameraIntrinsics intrinsics;
    std::cout << std::endl;
    if (!args.intrinsics_file.empty()) {
        std::cout << "Loading intrinsics from file: " << args.intrinsics_file << std::endl;
        intrinsics = loadIntrinsics(args.intrinsics_file);
        if (intrinsics.valid()) {
            std::cout << "Using file-provided intrinsics for point cloud generation." << std::endl;
        }
    }
    if (!intrinsics.valid()) {
        std::cout << "Querying camera intrinsics..." << std::endl;
        intrinsics = camera.getIntrinsics();
        if (intrinsics.valid()) {
            std::cout << "Using camera-provided intrinsics for point cloud generation." << std::endl;
        } else {
            std::cout << "Could not get valid intrinsics. Point cloud will not be generated." << std::endl;
        }
    }

    // Read IR→RGB extrinsics from camera (physical device property, used regardless
    // of whether intrinsics came from file or camera calibration)
    {
        float rot[9], trans[3];
        if (camera.getIRtoRGBExtrinsics(rot, trans)) {
            for (int i = 0; i < 9; ++i) intrinsics.ir_to_rgb_rot[i] = rot[i];
            intrinsics.ir_to_rgb_trans[0] = trans[0];
            intrinsics.ir_to_rgb_trans[1] = trans[1];
            intrinsics.ir_to_rgb_trans[2] = trans[2];
            std::cout << "Point cloud will be transformed from left-IR to RGB coordinate system." << std::endl;
        }
    }

    // Configure stereo engine
    std::cout << std::endl;
    StereoConfig config;
    config.input_height = args.model_height;
    config.input_width = args.model_width;
    config.max_disp = args.max_disp;
    config.valid_iters = args.valid_iters;
    config.use_fp16 = args.use_fp16;
    config.zfar = args.zfar;
    config.denoise_cloud = !args.no_denoise;
    config.updateDerived();

    FastFoundationStereoEngine engine;
    if (!engine.initialize(args.feature_engine, args.post_engine, config)) {
        std::cerr << "Error: Failed to initialize inference engine" << std::endl;
        camera.stop();
        return 1;
    }

    if (args.warmup_iters > 0) {
        std::cout << std::endl;
        std::cout << "Warming up engine..." << std::endl;
        engine.warmup(args.warmup_iters);
    }

    int ret;
    if (args.gui_mode) {
        ret = guiMode(camera, engine, intrinsics, args);
    } else {
        ret = headlessMode(camera, engine, intrinsics, args);
    }

    camera.stop();
    engine.release();
    return ret;
}
