@echo off
chcp 65001 >nul
echo ==========================================
echo  双目相机图像采集 Demo - 构建脚本
echo ==========================================
echo.

:: 检查 cmake
where cmake >nul 2>nul
if %errorlevel% neq 0 (
    echo [错误] 未找到 CMake，请先安装 CMake 3.10 或更高版本
    echo 下载地址: https://cmake.org/download/
    pause
    exit /b 1
)

:: 创建构建目录
if not exist build (
    echo 创建构建目录...
    mkdir build
)

cd build

echo.
echo 配置项目...
cmake .. -DCMAKE_BUILD_TYPE=Release -G "Visual Studio 17 2022" -A x64

if %errorlevel% neq 0 (
    echo [警告] Visual Studio 2022 配置失败，尝试 2019...
    cmake .. -DCMAKE_BUILD_TYPE=Release -G "Visual Studio 16 2019" -A x64
)

if %errorlevel% neq 0 (
    echo [警告] Visual Studio 2019 配置失败，尝试 2017...
    cmake .. -DCMAKE_BUILD_TYPE=Release -G "Visual Studio 15 2017 Win64"
)

if %errorlevel% neq 0 (
    echo [警告] 未找到 Visual Studio，尝试 Ninja...
    cmake .. -DCMAKE_BUILD_TYPE=Release -G Ninja
)

if %errorlevel% neq 0 (
    echo [错误] 项目配置失败
    pause
    exit /b 1
)

echo.
echo 构建项目...
cmake --build . --config Release

if %errorlevel% neq 0 (
    echo [错误] 构建失败
    pause
    exit /b 1
)

echo.
echo ==========================================
echo  构建成功！
echo ==========================================
echo.
echo 可执行文件位于: build\Release\stereo_capture.exe
echo.
echo 运行前请确保:
echo 1. 相机已连接
echo 2. 将 OrbbecSDK.dll 复制到可执行文件所在目录（如需要）
echo.
pause
# 最稳定的配置
.\stereo_capture.exe -r 1280x800