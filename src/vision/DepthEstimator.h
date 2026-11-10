#pragma once
#include <opencv2/opencv.hpp>
#include <glad/glad.h>
#include <memory>
#include <string>
#include <iostream>

/*
Estimates depth from the camera feed to enable occlusion
Virtual objects can go behind real furniture
*/
class DepthEstimator {
public:

    DepthEstimator(int width, int height, const std::string& depthEstimationMethod)
    : 
    width_(width), 
    height_(height), 
    depthEstimationMethod_(depthEstimationMethod) {
        
        // Create depth texture for GPU
        glGenTextures(1, &depthTexture_);
        glBindTexture(GL_TEXTURE_2D, depthTexture_);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_R32F, width, height, 0,
                     GL_RED, GL_FLOAT, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        
        std::cout << "DepthEstimator initialized: " << width << "x" << height 
                  << ", depth estimation method: " << depthEstimationMethod_ << std::endl;
    }
    
    DepthEstimator(const DepthEstimator&) = delete;
    
    DepthEstimator& operator=(const DepthEstimator&) = delete;

    ~DepthEstimator() {
        glDeleteTextures(1, &depthTexture_);
    }
    
    /*
    Method 1: Simple edge-based depth estimation
    Assumes objects with strong edges are closer
    */
    void estimateDepthFromEdges(const cv::Mat& frame) {
        cv::Mat gray, edges, blurred;
        
        // Convert to grayscale
        cv::cvtColor(frame, gray, cv::COLOR_RGB2GRAY);
        
        // Detect edges (objects with strong edges are likely closer)
        cv::Canny(gray, edges, 50, 150);
        
        // Dilate edges to create depth regions
        cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(5, 5));
        cv::dilate(edges, edges, kernel);
        
        // Blur to smooth depth transitions
        cv::GaussianBlur(edges, blurred, cv::Size(15, 15), 5.0);
        
        // Convert to float depth map (0 = far, 1 = near)
        blurred.convertTo(depthMap_, CV_32F, 1.0/255.0);
        
        // Invert so edges (objects) are closer
        depthMap_ = 1.0f - depthMap_;
        
        // Apply distance scaling (objects further have less depth variation)
        depthMap_ = depthMap_ * 0.7f + 0.3f; // Range [0.3, 1.0]
        
        uploadDepthToGPU();
    }
    
    /*
    Method 2: Color-based segmentation depth
    Assumes certain colors/regions are at certain depths
    */
    void estimateDepthFromSegmentation(const cv::Mat& frame) {
        cv::Mat hsv, mask;
        cv::cvtColor(frame, hsv, cv::COLOR_RGB2HSV);
        
        // Create depth layers based on image segmentation
        depthMap_ = cv::Mat::ones(height_, width_, CV_32F) * 0.5f; // Default mid-depth
        
        // Top of frame (far wall) is further away; bottom (floor near the camera) is closer
        for (int y = 0; y < height_; y++) {
            float depthValue = 0.9f - (static_cast<float>(y) / height_) * 0.4f;
            for (int x = 0; x < width_; x++) {
                depthMap_.at<float>(y, x) = depthValue;
            }
        }
        
        // Apply edge detection to find foreground objects
        cv::Mat gray, edges;
        cv::cvtColor(frame, gray, cv::COLOR_RGB2GRAY);
        cv::Canny(gray, edges, 30, 100);
        
        // Objects with edges are closer
        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                if (edges.at<uchar>(y, x) > 0) {
                    depthMap_.at<float>(y, x) = std::min(depthMap_.at<float>(y, x) * 0.5f, 0.3f);
                }
            }
        }
        
        // Smooth the depth map
        cv::GaussianBlur(depthMap_, depthMap_, cv::Size(21, 21), 8.0);
        
        uploadDepthToGPU();
    }
    
    /*
    Method 3: Marker-relative depth
    Uses ArUco marker as depth reference
    */
    void estimateDepthFromMarker(const cv::Mat& frame, 
                                  const std::vector<std::vector<cv::Point2f>>& markerCorners,
                                  float markerDepth) {
        // Initialize with far depth
        depthMap_ = cv::Mat::ones(height_, width_, CV_32F) * 0.9f;
        
        if (markerCorners.empty()) {
            uploadDepthToGPU();
            return;
        }
        
        // Calculate marker bounding box
        const auto& corners = markerCorners[0];
        float minX = corners[0].x, maxX = corners[0].x;
        float minY = corners[0].y, maxY = corners[0].y;
        
        for (const auto& corner : corners) {
            minX = std::min(minX, corner.x);
            maxX = std::max(maxX, corner.x);
            minY = std::min(minY, corner.y);
            maxY = std::max(maxY, corner.y);
        }
        
        // Marker region has known depth
        cv::Rect markerRect(
            static_cast<int>(minX),
            static_cast<int>(minY),
            static_cast<int>(maxX - minX),
            static_cast<int>(maxY - minY)
        );
        
        // Ensure rect is within image bounds
        markerRect &= cv::Rect(0, 0, width_, height_);
        
        if (markerRect.area() > 0) {
            depthMap_(markerRect) = markerDepth;
        }
        
        // Use edges to find other objects
        cv::Mat gray, edges;
        cv::cvtColor(frame, gray, cv::COLOR_RGB2GRAY);
        cv::Canny(gray, edges, 40, 120);
        
        // Dilate to create object regions
        cv::Mat kernel = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(7, 7));
        cv::dilate(edges, edges, kernel);
        
        // Objects with edges might be at similar depth to marker or closer
        for (int y = 0; y < height_; y++) {
            for (int x = 0; x < width_; x++) {
                if (edges.at<uchar>(y, x) > 0) {
                    // Objects are likely between marker depth and camera
                    depthMap_.at<float>(y, x) = markerDepth * 0.7f;
                }
            }
        }
        
        // Smooth for realistic transitions
        cv::GaussianBlur(depthMap_, depthMap_, cv::Size(25, 25), 10.0);
        
        uploadDepthToGPU();
    }
    
    /*
    Method 4: Advanced - Deep learning depth estimation
    Placeholder for integration with depth estimation models
    e.g., MiDaS, DPT, etc.)
    */
    // void estimateDepthWithDeepLearning(const cv::Mat& frame) {
    //     // TODO: Integrate depth estimation model
    //     // For now, fall back to edge-based
    //     estimateDepthFromEdges(frame);
    // }
    
    void estimateDepth(
        const cv::Mat& frame, 
        const std::vector<std::vector<cv::Point2f>>& markerCorners,
        float markerDepth) {
        switch(depthEstimConverter(depthEstimationMethod_)) {

            case depthEstim::edgeBased:
                estimateDepthFromEdges(frame);
                break;

            case depthEstim::colourBased:
                estimateDepthFromSegmentation(frame);
                break;

            case depthEstim::markerBased:
                estimateDepthFromMarker(frame, markerCorners, markerDepth);
                break;

            default:
                std::cerr << depthEstimationMethod_
                          << " is not a valid depth estimation method."
                          << "Select among 'edge-based', 'colour-based' and 'marker-based'." 
                          << std::endl;
        }
    }

    /*
    Get OpenGL texture ID for depth map
    */
    GLuint getDepthTexture() const {
        return depthTexture_;
    }
    
    /*
    Get the CPU depth map for debugging
    */
    const cv::Mat& getDepthMap() const {
        return depthMap_;
    }
    
    /*
    Bind depth texture for rendering
    */
    void bindDepthTexture(int unit = 1) const {
        glActiveTexture(GL_TEXTURE0 + unit);
        glBindTexture(GL_TEXTURE_2D, depthTexture_);
    }

private:

    int width_, height_;

    std::string depthEstimationMethod_;

    cv::Mat depthMap_;

    GLuint depthTexture_ = 0;
    
    //- enum for depth estimation methods
    enum class depthEstim{
        edgeBased,
        colourBased,
        markerBased,
        unknown
    };

    void uploadDepthToGPU() {
        // depthMap_ is top-down like the camera frame; the shader flips Y when sampling
        glBindTexture(GL_TEXTURE_2D, depthTexture_);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width_, height_,
                        GL_RED, GL_FLOAT, depthMap_.ptr<float>());
    }

    depthEstim depthEstimConverter(const std::string& s){
        if (s == "edge-based") return depthEstim::edgeBased;
        if (s == "colour-based") return depthEstim::colourBased;
        if (s == "marker-based") return depthEstim::markerBased;
        return depthEstim::unknown;
    }
};
