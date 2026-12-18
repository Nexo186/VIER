@echo off
rem Generated with Muse Ember 1.1 Free; reviewed by: not yet reviewed
rem VIER Windows build (MSYS2 UCRT64 Qt6/FFmpeg). Override with env vars:
rem   MSYS2_ROOT (default C:\msys64), BUILD_DIR, BUILD_TYPE
setlocal
set "MSYS2_ROOT=%MSYS2_ROOT%"
if "%MSYS2_ROOT%"=="" set "MSYS2_ROOT=C:\msys64"
set "PATH=%MSYS2_ROOT%\ucrt64\bin;%PATH%"
set "PKG_CONFIG_PATH=%MSYS2_ROOT%\ucrt64\lib\pkgconfig"
if "%BUILD_DIR%"=="" set "BUILD_DIR=build\windows-ucrt"
if "%BUILD_TYPE%"=="" set "BUILD_TYPE=Release"
cmake -S . -B "%BUILD_DIR%" -G Ninja ^
  -DCMAKE_C_COMPILER=%MSYS2_ROOT%/ucrt64/bin/gcc.exe ^
  -DCMAKE_CXX_COMPILER=%MSYS2_ROOT%/ucrt64/bin/g++.exe ^
  -DCMAKE_PREFIX_PATH=%MSYS2_ROOT%/ucrt64 ^
  -DPKG_CONFIG_EXECUTABLE=%MSYS2_ROOT%/ucrt64/bin/pkg-config.exe ^
  -DCMAKE_BUILD_TYPE=%BUILD_TYPE% || exit /b 1
cmake --build "%BUILD_DIR%" -j4 || exit /b 1
"%BUILD_DIR%\vier_tests.exe"
exit /b %ERRORLEVEL%
