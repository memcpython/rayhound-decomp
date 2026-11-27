@echo off
setlocal
cd /d "%~dp0.."
set "SDL_SOURCE=../SDL3-3.4.20"
if not "%~1"=="" set "SDL_SOURCE=%~1"
set "ORIGINAL_DIR=%~2"
cmake -S . -B build -DRH_BUILD_SDL=ON -DRH_SDL_SOURCE="%SDL_SOURCE%" -DRH_ORIGINAL_DIR="%ORIGINAL_DIR%" -DSDL_SHARED=OFF -DSDL_STATIC=ON
if errorlevel 1 exit /b 1
cmake --build build --config Release --parallel
if errorlevel 1 exit /b 1
ctest --test-dir build -C Release --output-on-failure
if errorlevel 1 exit /b 1
echo Build succeeded. Launch with build\Release\rayhound.exe --assets ../rh093 --mute
