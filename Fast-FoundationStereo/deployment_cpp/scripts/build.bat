@echo off
REM Build script for Windows

setlocal enabledelayedexpansion

set "SCRIPT_DIR=%~dp0"
set "PROJECT_DIR=%SCRIPT_DIR%.."
set "BUILD_DIR=%PROJECT_DIR%\build"

REM Default values
set "BUILD_TYPE=Release"
set "TENSORRT_ROOT=%TENSORRT_ROOT%"
set "CUDA_ROOT=%CUDA_PATH%"

REM Parse arguments
:parse_args
if "%~1"=="" goto :done_parsing
if "%~1"=="--debug" (
    set "BUILD_TYPE=Debug"
    shift
    goto :parse_args
)
if "%~1"=="--tensorrt" (
    set "TENSORRT_ROOT=%~2"
    shift
    shift
    goto :parse_args
)
if "%~1"=="--cuda" (
    set "CUDA_ROOT=%~2"
    shift
    shift
    goto :parse_args
)
if "%~1"=="--clean" (
    echo Cleaning build directory...
    if exist "%BUILD_DIR%" rmdir /s /q "%BUILD_DIR%"
    shift
    goto :parse_args
)
echo Unknown option: %~1
exit /b 1

:done_parsing

echo ========================================
echo Building Fast-FoundationStereo C++
echo ========================================
echo Build type: %BUILD_TYPE%
echo TensorRT: %TENSORRT_ROOT%
echo CUDA: %CUDA_ROOT%
echo ========================================
echo.

REM Create build directory
if not exist "%BUILD_DIR%" mkdir "%BUILD_DIR%"
cd /d "%BUILD_DIR%"

REM Configure
echo Configuring with CMake...
cmake .. ^
    -G "Visual Studio 16 2019" -A x64 ^
    -DTENSORRT_ROOT="%TENSORRT_ROOT%" ^
    -DCUDA_TOOLKIT_ROOT_DIR="%CUDA_ROOT%"

if errorlevel 1 (
    echo CMake configuration failed!
    exit /b 1
)

REM Build
echo.
echo Building...
cmake --build . --config %BUILD_TYPE% --parallel

if errorlevel 1 (
    echo Build failed!
    exit /b 1
)

echo.
echo ========================================
echo Build completed successfully!
echo Binary location: %BUILD_DIR%\%BUILD_TYPE%\ff_stereo_inference.exe
echo ========================================

endlocal
