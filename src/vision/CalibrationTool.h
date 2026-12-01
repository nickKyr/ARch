#pragma once
#include <string>

// Interactive camera calibration with a ChArUco board (OpenCV HighGUI window, no OpenGL).
//   SPACE  add the current view (needs enough board corners)
//   C      calibrate with the collected views and save
//   ESC    quit without saving
// Returns 0 on success.
int runCalibration(int cameraIndex, const std::string& outputPath);

// Printable assets
bool writeCalibrationBoard(const std::string& path);                         // A4 landscape at 300 DPI
bool writeMarker(const std::string& path, int id, int markerPixels = 600);   // DICT_6X6_250

// The board layout used by runCalibration / writeCalibrationBoard
struct CalibrationBoardSpec {
    static constexpr int squaresX = 7;
    static constexpr int squaresY = 5;
    static constexpr float squareLength = 0.035f;   // metres (scale does not affect intrinsics)
    static constexpr float markerLength = 0.026f;
};
