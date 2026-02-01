#pragma once
#include <opencv2/opencv.hpp>
#include <glm/glm.hpp>
#include <iostream>

/*
 OcclusionDebugger - Visualize and debug occlusion behavior
 Shows you exactly where objects are and why occlusion happens/doesn't happen
*/
class OcclusionDebugger {
public:
    
    /*
     Method 1: Show depth map with object overlay
     Visualize the estimated depth alongside where your virtual object is
    */
    static void visualizeDepthWithObject(
        const cv::Mat& depthMap,
        const glm::vec3& objectWorldPos,
        const glm::mat4& view,
        const glm::mat4& projection,
        int screenWidth,
        int screenHeight,
        bool flipVertical = false
    ) {
        // Convert depth map to color visualization
        cv::Mat depthVis;
        depthMap.convertTo(depthVis, CV_8U, 255.0);
        if (flipVertical) {
            cv::flip(depthVis, depthVis, 0);
        }        
        cv::applyColorMap(depthVis, depthVis, cv::COLORMAP_JET);
        
        // Project object position to screen space
        glm::vec4 clipSpace = projection * view * glm::vec4(objectWorldPos, 1.0f);
        glm::vec3 ndc = glm::vec3(clipSpace) / clipSpace.w;
        
        // Convert NDC to screen coordinates
        int screenX = static_cast<int>((ndc.x * 0.5f + 0.5f) * screenWidth);
        int screenY = static_cast<int>((1.0f - (ndc.y * 0.5f + 0.5f)) * screenHeight);
        
        // Flip Y coordinate if image was flipped
        if (flipVertical) {
            screenY = screenHeight - 1 - screenY;
        }   

        // Draw crosshair where object is
        if (screenX >= 0 && screenX < screenWidth && 
            screenY >= 0 && screenY < screenHeight) {
            
            cv::circle(depthVis, cv::Point(screenX, screenY), 20, 
                      cv::Scalar(255, 255, 255), 2);
            cv::line(depthVis, cv::Point(screenX - 30, screenY), 
                    cv::Point(screenX + 30, screenY), 
                    cv::Scalar(255, 255, 255), 2);
            cv::line(depthVis, cv::Point(screenX, screenY - 30), 
                    cv::Point(screenX, screenY + 30), 
                    cv::Scalar(255, 255, 255), 2);
            
            // Show depth at object location
            int screenY = flipVertical ? (screenHeight - 1 - screenY) : screenY;
            float objectDepth = depthMap.at<float>(screenY, screenX);
            
            std::stringstream ss;
            ss << std::fixed << std::setprecision(2);
            ss << "Obj: " << objectDepth;
            cv::putText(depthVis, ss.str(), 
                       cv::Point(screenX + 25, screenY - 10),
                       cv::FONT_HERSHEY_SIMPLEX, 0.5, 
                       cv::Scalar(255, 255, 255), 2);
        }
        
        // Add legend
        cv::putText(depthVis, "BLUE = FAR", cv::Point(10, 30),
                   cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(255, 0, 0), 2);
        cv::putText(depthVis, "RED = NEAR", cv::Point(10, 60),
                   cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(0, 0, 255), 2);
        cv::putText(depthVis, "+ = Virtual Object", cv::Point(10, 90),
                   cv::FONT_HERSHEY_SIMPLEX, 0.7, cv::Scalar(255, 255, 255), 2);
        
        cv::imshow("Depth Map with Object Location", depthVis);
    }
    
    /**
     * Method 2: Side-by-side comparison
     * Camera view | Depth map | Occlusion mask
     */
    static void visualizeSideBySide(
        const cv::Mat& cameraFrame,
        const cv::Mat& depthMap,
        const std::vector<glm::vec3>& objectPositions,
        const glm::mat4& view,
        const glm::mat4& projection,
        bool flipVertical = false
    ) {
        // Create color visualizations
        cv::Mat camera, depth, occlusion;
        if (flipVertical) {
            cv::flip(cameraFrame, cameraFrame, 0);
        }
        // Camera view (convert RGB to BGR for display)
        cv::cvtColor(cameraFrame, camera, cv::COLOR_RGB2BGR);

        // Depth map (colorized)
        depthMap.convertTo(depth, CV_8U, 255.0);
        if (flipVertical) {
            cv::flip(depth, depth, 0);
        }
        cv::applyColorMap(depth, depth, cv::COLORMAP_JET);
        
        // Occlusion mask (where objects would be occluded)
        cv::Mat occlusionMask = cv::Mat::zeros(depthMap.size(), CV_8U);
        
        // Draw object positions on all three views
        for (const auto& objPos : objectPositions) {
            // Project to screen
            glm::vec4 clipSpace = projection * view * glm::vec4(objPos, 1.0f);
            glm::vec3 ndc = glm::vec3(clipSpace) / clipSpace.w;
            
            int x = static_cast<int>((ndc.x * 0.5f + 0.5f) * cameraFrame.cols);
            int y = static_cast<int>((1.0f - (ndc.y * 0.5f + 0.5f)) * cameraFrame.rows);
            
            y = flipVertical ? (cameraFrame.rows - 1 - y) : y;

            if (x >= 0 && x < cameraFrame.cols && 
                y >= 0 && y < cameraFrame.rows) {
                
                // Mark on camera view
                cv::circle(camera, cv::Point(x, y), 10, cv::Scalar(0, 255, 0), -1);
                
                // Mark on depth view
                cv::circle(depth, cv::Point(x, y), 10, cv::Scalar(255, 255, 255), 2);
                
                // Check occlusion
                float realDepth = depthMap.at<float>(y, x);
                float virtualDepth = -glm::dot(glm::vec3(view[2]), objPos - glm::vec3(view[3]));
                float normalizedVirtualDepth = (virtualDepth - 0.1f) / 4.9f;
                
                bool occluded = realDepth < normalizedVirtualDepth - 0.02f;
                
                if (occluded) {
                    cv::circle(occlusionMask, cv::Point(x, y), 30, cv::Scalar(255), -1);
                }
            }
        }

        if (flipVertical) {
            cv::flip(occlusionMask, occlusionMask, 0);
        }    

        // Apply color to occlusion mask
        cv::Mat occlusionColor;
        cv::applyColorMap(occlusionMask, occlusionColor, cv::COLORMAP_HOT);
        
        // Combine into single image
        cv::Mat combined;
        cv::hconcat(std::vector<cv::Mat>{camera, depth, occlusionColor}, combined);
        
        // Add labels
        cv::putText(combined, "Camera View", cv::Point(10, 30),
                   cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(255, 255, 255), 2);
        cv::putText(combined, "Depth Estimate", cv::Point(camera.cols + 10, 30),
                   cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(255, 255, 255), 2);
        cv::putText(combined, "Occlusion Mask", cv::Point(camera.cols * 2 + 10, 30),
                   cv::FONT_HERSHEY_SIMPLEX, 0.8, cv::Scalar(255, 255, 255), 2);
        
        cv::imshow("Occlusion Debug - Side by Side", combined);
    }
    
    /**
     * Method 3: Print detailed depth information at cursor/object location
     */
    static void printDepthInfo(
        const cv::Mat& depthMap,
        const glm::vec3& objectWorldPos,
        const glm::mat4& view,
        const glm::mat4& projection,
        int screenWidth,
        int screenHeight,
        float occlusionThreshold
    ) {
        // Project object to screen
        glm::vec4 clipSpace = projection * view * glm::vec4(objectWorldPos, 1.0f);
        glm::vec3 ndc = glm::vec3(clipSpace) / clipSpace.w;
        
        int screenX = static_cast<int>((ndc.x * 0.5f + 0.5f) * screenWidth);
        int screenY = static_cast<int>((1.0f - (ndc.y * 0.5f + 0.5f)) * screenHeight);
        
        if (screenX >= 0 && screenX < screenWidth && 
            screenY >= 0 && screenY < screenHeight) {
            
            // Get real-world depth estimate at that pixel
            float realWorldDepth = depthMap.at<float>(screenY, screenX);
            
            // Calculate virtual object's depth
            glm::vec4 viewSpace = view * glm::vec4(objectWorldPos, 1.0f);
            float virtualDepth = -viewSpace.z;
            float normalizedVirtualDepth = (virtualDepth - 0.1f) / 4.9f;
            
            // Calculate if occluded
            bool occluded = realWorldDepth < normalizedVirtualDepth - occlusionThreshold;
            
            std::cout << "\n=== OCCLUSION DEBUG INFO ===" << std::endl;
            std::cout << "Object World Position: (" 
                      << objectWorldPos.x << ", " 
                      << objectWorldPos.y << ", " 
                      << objectWorldPos.z << ")" << std::endl;
            std::cout << "Screen Position: (" << screenX << ", " << screenY << ")" << std::endl;
            std::cout << "Real-world depth (estimated): " << realWorldDepth << std::endl;
            std::cout << "Virtual object depth (actual): " << normalizedVirtualDepth << std::endl;
            std::cout << "Depth difference: " << (normalizedVirtualDepth - realWorldDepth) << std::endl;
            std::cout << "Occlusion threshold: " << occlusionThreshold << std::endl;
            std::cout << "Is occluded? " << (occluded ? "YES ✓" : "NO ✗") << std::endl;
            
            if (occluded) {
                std::cout << "→ Real object is CLOSER than virtual object" << std::endl;
                std::cout << "→ Virtual object will be HIDDEN" << std::endl;
            } else {
                std::cout << "→ Virtual object is CLOSER than real objects" << std::endl;
                std::cout << "→ Virtual object will be VISIBLE" << std::endl;
            }
            std::cout << "==========================\n" << std::endl;
        }
    }
    
    /*
     Method 4: Draw bounding box around where object would be occluded
     Colour pixels based on occlusion on top of the camera stream.
     */
    static cv::Mat highlightOcclusionRegions(
        const cv::Mat& cameraFrame,
        const cv::Mat& depthMap,
        float occlusionThreshold,
        bool flipVertical = false
    ) {
        cv::Mat output;
        cv::cvtColor(cameraFrame, output, cv::COLOR_RGB2BGR);
        
        // Create overlay showing occlusion regions
        cv::Mat overlay = output.clone();
        
        for (int y = 0; y < depthMap.rows; y += 10) {
            for (int x = 0; x < depthMap.cols; x += 10) {
                float depth = depthMap.at<float>(y, x);
                int displayY = flipVertical ? (depthMap.rows - 1 - y) : y;
                
                // If depth indicates "close" object (high occlusion potential)
                if (depth < 0.4f) {  // Close to camera
                    cv::circle(overlay, cv::Point(x, displayY), 5, 
                    cv::Scalar(0, 0, 255), -1);  // Red = occludes
                } else if (depth < 0.7f) {  // Mid-range
                    cv::circle(overlay, cv::Point(x, displayY), 5, 
                    cv::Scalar(0, 255, 255), -1);  // Yellow = might occlude
                }
            }
        }
          
        // Blend overlay with original
        cv::addWeighted(output, 0.7, overlay, 0.3, 0, output);
        
        // Add legend
        cv::rectangle(output, cv::Point(10, 10), cv::Point(300, 110), 
                     cv::Scalar(0, 0, 0), -1);
        cv::putText(output, "RED = Will occlude", cv::Point(20, 40),
                   cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 0, 255), 2);
        cv::putText(output, "YELLOW = Might occlude", cv::Point(20, 70),
                   cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(0, 255, 255), 2);
        cv::putText(output, "NONE = Won't occlude", cv::Point(20, 100),
                   cv::FONT_HERSHEY_SIMPLEX, 0.6, cv::Scalar(255, 255, 255), 2);
        
        return output;
    }
    
    /**
     * Method 5: Real-time depth sampling at mouse position
     * Call this with mouse coordinates to see depth at that location
     */
    static void sampleDepthAtPosition(
        const cv::Mat& depthMap,
        int mouseX,
        int mouseY,
        bool flipVertical = false
    ) {
        mouseY = flipVertical ? (depthMap.rows - 1 - mouseY) : mouseY;
        if (mouseX >= 0 && mouseX < depthMap.cols && 
            mouseY >= 0 && mouseY < depthMap.rows) {
            
            float depth = depthMap.at<float>(mouseY, mouseX);
            
            std::cout << "Depth at (" << mouseX << ", " << mouseY << "): " 
                      << depth << std::endl;
            
            if (depth < 0.3f) {
                std::cout << "  → Very close to camera (will occlude)" << std::endl;
            } else if (depth < 0.5f) {
                std::cout << "  → Close to camera (likely occludes)" << std::endl;
            } else if (depth < 0.7f) {
                std::cout << "  → Mid-range (may or may not occlude)" << std::endl;
            } else {
                std::cout << "  → Far from camera (won't occlude)" << std::endl;
            }
        }
    }
    
    /**
     * Method 6: Check specific object against scene depth
     */
    static void checkObjectOcclusion(
        const cv::Mat& depthMap,
        const glm::vec3& objectCenter,
        float objectRadius,  // Bounding sphere radius
        const glm::mat4& view,
        const glm::mat4& projection,
        int screenWidth,
        int screenHeight,
        float occlusionThreshold
    ) {
        std::cout << "\n=== OBJECT OCCLUSION CHECK ===" << std::endl;
        
        // Sample multiple points on the object
        std::vector<glm::vec3> samplePoints = {
            objectCenter,
            objectCenter + glm::vec3(objectRadius, 0, 0),
            objectCenter + glm::vec3(-objectRadius, 0, 0),
            objectCenter + glm::vec3(0, objectRadius, 0),
            objectCenter + glm::vec3(0, -objectRadius, 0),
            objectCenter + glm::vec3(0, 0, objectRadius),
            objectCenter + glm::vec3(0, 0, -objectRadius),
        };
        
        int occludedCount = 0;
        int visibleCount = 0;
        
        for (const auto& point : samplePoints) {
            glm::vec4 clipSpace = projection * view * glm::vec4(point, 1.0f);
            glm::vec3 ndc = glm::vec3(clipSpace) / clipSpace.w;
            
            int x = static_cast<int>((ndc.x * 0.5f + 0.5f) * screenWidth);
            int y = static_cast<int>((1.0f - (ndc.y * 0.5f + 0.5f)) * screenHeight);
            
            if (x >= 0 && x < screenWidth && y >= 0 && y < screenHeight) {
                float realDepth = depthMap.at<float>(y, x);
                
                glm::vec4 viewSpace = view * glm::vec4(point, 1.0f);
                float virtualDepth = ((-viewSpace.z) - 0.1f) / 4.9f;
                
                if (realDepth < virtualDepth - occlusionThreshold) {
                    occludedCount++;
                } else {
                    visibleCount++;
                }
            }
        }
        
        float occlusionPercent = (float)occludedCount / samplePoints.size() * 100.0f;
        
        std::cout << "Sample points checked: " << samplePoints.size() << std::endl;
        std::cout << "Occluded: " << occludedCount << std::endl;
        std::cout << "Visible: " << visibleCount << std::endl;
        std::cout << "Occlusion: " << std::fixed << std::setprecision(1) 
                  << occlusionPercent << "%" << std::endl;
        
        if (occlusionPercent > 75.0f) {
            std::cout << "STATUS: Mostly OCCLUDED (behind real object)" << std::endl;
        } else if (occlusionPercent > 25.0f) {
            std::cout << "STATUS: Partially OCCLUDED" << std::endl;
        } else {
            std::cout << "STATUS: Mostly VISIBLE (in front of real objects)" << std::endl;
        }
        
        std::cout << "============================\n" << std::endl;
    }
};

// Mouse callback helper for interactive depth sampling
class MouseDepthSampler {
public:
    static void setup(const cv::Mat& depthMap, bool flipVertical = false) {
        depthMap_ = depthMap;
        flipVertical_ = flipVertical;
        cv::namedWindow("Depth Sampler");
        cv::setMouseCallback("Depth Sampler", onMouse, nullptr);
    }
    
private:
    static cv::Mat depthMap_;
    static bool flipVertical_;
    
    static void onMouse(int event, int x, int y, int flags, void* userdata) {
        if (event == cv::EVENT_MOUSEMOVE || event == cv::EVENT_LBUTTONDOWN) {
            y = flipVertical_ ? (depthMap_.rows - 1 - y) : y;

            if (x >= 0 && x < depthMap_.cols && y >= 0 && y < depthMap_.rows) {
                float depth = depthMap_.at<float>(y, x);
                std::cout << "Mouse at (" << x << ", " << y 
                          << ") → Depth: " << depth << std::endl;
            }
        }
    }
};

cv::Mat MouseDepthSampler::depthMap_;
bool MouseDepthSampler::flipVertical_ = false;
