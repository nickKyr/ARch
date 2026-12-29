#include <filesystem>
#include <iostream>
#include <string>

#include "app/Application.h"
#include "app/CommandLine.h"
#include "app/Paths.h"
#include "vision/CalibrationTool.h"

namespace fs = std::filesystem;

namespace {

int calibrate(const AppConfig& config) {
    const fs::path out = calibrationPath(config);
    std::error_code ec;
    if (out.has_parent_path()) fs::create_directories(out.parent_path(), ec);
    return runCalibration(config.cameraIndex, out.string());
}

int makeMarker(int id, const AppConfig& config) {
    const std::string out = "aruco_6x6_250_id" + std::to_string(id) + ".png";
    const bool ok = writeMarker(out, id);
    std::cout << (ok ? "Wrote " : "Failed to write ") << out << "\nPrint it so the black square measures "
              << config.markerLength * 100.0f << " cm (or measure it and change markerLength).\n";
    return ok ? 0 : 1;
}

int makeBoard() {
    const bool ok = writeCalibrationBoard("charuco_board_a4.png");
    std::cout << (ok ? "Wrote charuco_board_a4.png (print A4 landscape, 100%)\n"
                     : "Failed to write charuco_board_a4.png\n");
    return ok ? 0 : 1;
}

int run(int argc, char* argv[]) {
    std::string error;
    const auto cl = parseCommandLine(argc, argv, error);
    if (!cl) {
        std::cerr << error << "\n" << kUsage;
        return 2;
    }

    switch (cl->action) {
        case CommandLine::Action::Calibrate: return calibrate(cl->config);
        case CommandLine::Action::MakeMarker: return makeMarker(cl->markerToMake, cl->config);
        case CommandLine::Action::MakeBoard: return makeBoard();
        case CommandLine::Action::Run: break;
    }

    if (cl->debug) std::cout << "[debug] Debug mode enabled\n";
    Application app(cl->config, cl->debug, executableDir(argv[0]));
    return app.run();
}

}   // namespace

// Nothing may escape main: an uncaught exception would end the program without a message
int main(int argc, char* argv[]) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) { std::cerr << "Fatal error: " << e.what() << '\n'; } catch (...) {
        std::cerr << "Fatal error\n";
    }
    return 1;
}
