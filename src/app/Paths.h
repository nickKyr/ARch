#pragma once

#include <filesystem>
#include <string>

#include "app/AppConfig.h"

// Directory of the running executable. Shaders and models are deployed next to it
// (build/ during development, the bundle in a release).
std::filesystem::path executableDir(const char* argv0);

// Shipped assets (shaders, models) live next to the executable
std::filesystem::path resolveNextTo(const std::filesystem::path& exeDir, const std::string& p);

// The calibration belongs to the camera, not to a build: <repo>/calibration/calibration.yaml
// (set by CMake), so `rm -rf build` does not delete it
std::filesystem::path defaultCalibrationPath();

// --calib FILE relative to the current directory, else the default
std::filesystem::path calibrationPath(const AppConfig& config);
