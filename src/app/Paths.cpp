#include "app/Paths.h"

#include <cstdint>
#if defined(__APPLE__)
#include <mach-o/dyld.h>
#endif

namespace fs = std::filesystem;

fs::path executableDir(const char* argv0) {
    std::error_code ec;
#if defined(__APPLE__)
    char buf[4096];
    uint32_t size = sizeof(buf);
    if (_NSGetExecutablePath(buf, &size) == 0) {
        fs::path p = fs::canonical(buf, ec);
        if (!ec) return p.parent_path();
    }
#elif defined(__linux__)
    fs::path p = fs::read_symlink("/proc/self/exe", ec);
    if (!ec) return p.parent_path();
#endif
    return fs::absolute(argv0, ec).parent_path();
}

fs::path resolveNextTo(const fs::path& exeDir, const std::string& p) {
    const fs::path path(p);
    return path.is_absolute() ? path : exeDir / path;
}

fs::path defaultCalibrationPath() {
#ifdef ARCH_CALIBRATION_DIR
    return fs::path(ARCH_CALIBRATION_DIR) / "calibration.yaml";
#else
    return "calibration.yaml";   // built without CMake: current directory
#endif
}

fs::path calibrationPath(const AppConfig& config) {
    if (config.calibrationFile.empty()) return defaultCalibrationPath();
    std::error_code ec;
    const fs::path p = fs::absolute(config.calibrationFile, ec);
    return ec ? fs::path(config.calibrationFile) : p;
}
