#include "CalibrationTool.h"

#include <iostream>
#include <vector>

#include <opencv2/calib3d.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <opencv2/objdetect/aruco_detector.hpp>
#include <opencv2/objdetect/charuco_detector.hpp>

#include "CameraCalibration.h"

namespace {

// A different dictionary from the anchor marker (6x6), so the board never anchors the scene
cv::aruco::CharucoBoard makeBoard() {
    using S = CalibrationBoardSpec;
    return cv::aruco::CharucoBoard(cv::Size(S::squaresX, S::squaresY), S::squareLength, S::markerLength,
                                   cv::aruco::getPredefinedDictionary(cv::aruco::DICT_5X5_100));
}

constexpr int kMinCornersPerView = 12;
constexpr int kMinViews = 15;
constexpr int kMaxFailedReads = 100;   // about 1 s of no frames: the camera is gone

}   // namespace

bool writeCalibrationBoard(const std::string& path) {
    // A4 landscape at 300 DPI: 3508 x 2480 px. 7 x 3.5 cm = 24.5 cm fits with margins.
    const int pxPerSquare = static_cast<int>(CalibrationBoardSpec::squareLength / 0.0254f * 300.0f);
    const cv::Size boardPx(CalibrationBoardSpec::squaresX * pxPerSquare,
                           CalibrationBoardSpec::squaresY * pxPerSquare);
    cv::Mat img;
    makeBoard().generateImage(boardPx, img, 0, 1);

    cv::Mat page(2480, 3508, CV_8U, cv::Scalar(255));
    img.copyTo(page(cv::Rect((page.cols - img.cols) / 2, (page.rows - img.rows) / 2, img.cols, img.rows)));
    cv::putText(page, "ARch calibration board - print at 100% (no 'fit to page'), keep it flat",
                cv::Point(150, 2400), cv::FONT_HERSHEY_SIMPLEX, 2.0, cv::Scalar(0), 4);
    return cv::imwrite(path, page);
}

bool writeMarker(const std::string& path, int id, int markerPixels) {
    cv::Mat marker;
    cv::aruco::generateImageMarker(cv::aruco::getPredefinedDictionary(cv::aruco::DICT_6X6_250), id,
                                   markerPixels, marker, 1);
    // White quiet zone: the detector needs contrast around the black border
    const int margin = markerPixels / 6;
    cv::copyMakeBorder(marker, marker, margin, margin, margin, margin, cv::BORDER_CONSTANT, cv::Scalar(255));
    return cv::imwrite(path, marker);
}

int runCalibration(int cameraIndex, const std::string& outputPath) {
    cv::VideoCapture cap(cameraIndex);
    if (!cap.isOpened()) {
        std::cerr << "Cannot open camera " << cameraIndex << "\n";
        return 1;
    }
    // Same request as the app, so the calibration matches what the app gets
    cap.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
    cap.set(cv::CAP_PROP_FRAME_HEIGHT, 720);

    const cv::aruco::CharucoBoard board = makeBoard();
    cv::aruco::CharucoDetector detector(board);

    std::vector<std::vector<cv::Point3f>> allObject;
    std::vector<std::vector<cv::Point2f>> allImage;
    cv::Size imageSize;

    std::cout << "Calibration: move the board around (tilted, near the corners, near and far).\n"
                 "SPACE = add view, C = calibrate & save, ESC = quit\n";

    const std::string window = "ARch calibration";
    cv::namedWindow(window);

    cv::Mat frame, gray, display;
    int failedReads = 0;
    bool windowShown = false;   // the window has reported itself visible at least once
    for (;;) {
        if (!cap.read(frame) || frame.empty()) {
            if (++failedReads >= kMaxFailedReads) {
                std::cerr << "Camera " << cameraIndex << " stopped delivering frames.\n";
                cv::destroyWindow(window);
                return 1;
            }
            cv::waitKey(10);   // keeps the window responsive while waiting
            continue;
        }
        failedReads = 0;
        imageSize = frame.size();
        cv::cvtColor(frame, gray, cv::COLOR_BGR2GRAY);

        std::vector<cv::Point2f> charucoCorners;
        std::vector<int> charucoIds;
        std::vector<std::vector<cv::Point2f>> markerCorners;
        std::vector<int> markerIds;
        detector.detectBoard(gray, charucoCorners, charucoIds, markerCorners, markerIds);

        frame.copyTo(display);
        // Markers alone, so "markers found but no corners" (wrong board) is visible
        if (!markerIds.empty()) cv::aruco::drawDetectedMarkers(display, markerCorners, markerIds);
        if (!charucoIds.empty()) {
            cv::aruco::drawDetectedCornersCharuco(display, charucoCorners, charucoIds, cv::Scalar(0, 255, 0));
        }
        // Show where views were taken, so coverage of the whole image is easy to judge
        for (const auto& view : allImage)
            for (const auto& p : view) cv::circle(display, p, 2, cv::Scalar(255, 128, 0), cv::FILLED);

        const std::string status = "views: " + std::to_string(allImage.size()) + "/" +
                                   std::to_string(kMinViews) +
                                   "   corners: " + std::to_string(charucoIds.size());
        cv::putText(display, status, cv::Point(20, 40), cv::FONT_HERSHEY_SIMPLEX, 1.0,
                    cv::Scalar(0, 255, 255), 2);
        cv::imshow(window, display);

        // Some backends set modifier bits above the key code
        const int key = static_cast<int>(static_cast<unsigned>(cv::waitKey(1)) & 0xFFU);

        // The close button: imshow would reopen the window, so treat it like ESC. Backends that
        // cannot report visibility return -1 and never set windowShown; ESC still works there.
        const double visible = cv::getWindowProperty(window, cv::WND_PROP_VISIBLE);
        if (visible > 0) windowShown = true;
        const bool closed = windowShown && visible < 1;

        if (key == 27 || closed) {
            std::cout << "Calibration cancelled.\n";
            if (!closed) cv::destroyWindow(window);
            return 1;
        }
        if (key == ' ') {
            if (static_cast<int>(charucoIds.size()) < kMinCornersPerView) {
                std::cout << "Not enough corners (" << charucoIds.size() << "), view skipped.\n";
                continue;
            }
            std::vector<cv::Point3f> obj;
            std::vector<cv::Point2f> img;
            board.matchImagePoints(charucoCorners, charucoIds, obj, img);
            allObject.push_back(obj);
            allImage.push_back(img);
            std::cout << "View " << allImage.size() << " added (" << img.size() << " corners)\n";
        }
        if (key == 'c' || key == 'C') {
            if (static_cast<int>(allImage.size()) < kMinViews) {
                std::cout << "Need at least " << kMinViews << " views.\n";
                continue;
            }
            cv::Mat K, D;
            std::vector<cv::Mat> rvecs, tvecs;
            const double rms = cv::calibrateCamera(allObject, allImage, imageSize, K, D, rvecs, tvecs);
            std::cout << "RMS reprojection error: " << rms << " px "
                      << (rms < 0.5   ? "(good)"
                          : rms < 1.0 ? "(ok)"
                                      : "(poor: retake views)")
                      << "\nK =\n"
                      << K << "\ndist = " << D << "\n";

            CameraCalibration calib;
            calib.fx = static_cast<float>(K.at<double>(0, 0));
            calib.fy = static_cast<float>(K.at<double>(1, 1));
            calib.cx = static_cast<float>(K.at<double>(0, 2));
            calib.cy = static_cast<float>(K.at<double>(1, 2));
            calib.dist = D.reshape(1, 1).clone();
            calib.imageWidth = imageSize.width;
            calib.imageHeight = imageSize.height;
            calib.rms = rms;
            if (!calib.save(outputPath)) {
                std::cerr << "Cannot write " << outputPath << "\n";
                return 1;
            }
            std::cout << "Saved " << outputPath << "\n";
            cv::destroyWindow(window);
            return 0;
        }
    }
}
