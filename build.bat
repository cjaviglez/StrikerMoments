@echo off
echo ===================================================
echo   Building Striker Moments (C++17 + raylib 5.5)
echo ===================================================

cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
if %errorlevel% neq 0 (
    echo [ERROR] CMake configure failed. Make sure CMake, Git, and a C++17 compiler are installed.
    pause
    exit /b 1
)

cmake --build build --config Release
if %errorlevel% neq 0 (
    echo [ERROR] Build failed.
    pause
    exit /b 1
)

if exist build\Release\striker_moments.exe (
    copy /Y build\Release\striker_moments.exe StrikerMoments.exe >nul
) else if exist build\striker_moments.exe (
    copy /Y build\striker_moments.exe StrikerMoments.exe >nul
)

echo.
echo [SUCCESS] Build complete! Launching StrikerMoments.exe...
start "" StrikerMoments.exe
