#pragma once
#include <opencv2/opencv.hpp>
#include <glm/glm.hpp>

/**
 * Estimates lighting conditions from the camera feed
 * to make virtual objects match the real environment
 */
class LightingEstimator {
public:
    
    struct LightingInfo {
        float brightness;          // Overall scene brightness (0-1)
        glm::vec3 ambientColor;    // Dominant color of room lighting
        glm::vec3 lightDirection;  // Estimated main light direction
        float lightIntensity;      // Main light intensity
        float contrast;            // Scene contrast (affects shadows)
    };
    
    /**
     * Analyze a camera frame to estimate lighting conditions
     */
    LightingInfo estimateLighting(const cv::Mat& frame) {
        LightingInfo info;
        
        // === 1. ESTIMATE OVERALL BRIGHTNESS ===
        cv::Mat grayFrame;
        cv::cvtColor(frame, grayFrame, cv::COLOR_RGB2GRAY);
        cv::Scalar meanBrightness = cv::mean(grayFrame);
        info.brightness = static_cast<float>(meanBrightness[0]) / 255.0f;
        
        // === 2. ESTIMATE AMBIENT COLOR (Color Temperature) ===
        // Sample the frame to find dominant color
        cv::Scalar meanColor = cv::mean(frame);
        info.ambientColor = glm::vec3(
            static_cast<float>(meanColor[0]) / 255.0f,  // R
            static_cast<float>(meanColor[1]) / 255.0f,  // G
            static_cast<float>(meanColor[2]) / 255.0f   // B
        );
        
        // === 3. ESTIMATE LIGHT DIRECTION ===
        // Analyze brightness gradients to find main light source
        cv::Mat gradX, gradY;
        cv::Sobel(grayFrame, gradX, CV_32F, 1, 0, 3);
        cv::Sobel(grayFrame, gradY, CV_32F, 0, 1, 3);
        
        // Average gradient direction indicates light source
        cv::Scalar avgGradX = cv::mean(gradX);
        cv::Scalar avgGradY = cv::mean(gradY);
        
        // Convert to light direction (lights come from bright areas)
        float dirX = static_cast<float>(avgGradX[0]) * 0.01f;
        float dirY = static_cast<float>(avgGradY[0]) * 0.01f; // image Y points down
        
        // Assume light is above and slightly in front
        info.lightDirection = glm::normalize(glm::vec3(dirX, -0.8f, dirY - 0.3f));
        
        // === 4. ESTIMATE LIGHT INTENSITY ===
        // Find brightest regions (likely light sources or bright reflections)
        double minVal, maxVal;
        cv::minMaxLoc(grayFrame, &minVal, &maxVal);
        info.lightIntensity = static_cast<float>(maxVal) / 255.0f;
        
        // === 5. ESTIMATE CONTRAST (Shadow harshness) ===
        cv::Mat stdDev, mean;
        cv::meanStdDev(grayFrame, mean, stdDev);
        info.contrast = static_cast<float>(stdDev.at<double>(0)) / 255.0f;
        
        // Smooth the estimates over time
        smoothLighting(info);

        return currentLighting_;
    }
    
    /**
     * Get the most recent lighting estimation
     */
    const LightingInfo& getCurrentLighting() const {
        return currentLighting_;
    }
    
private:
    LightingInfo currentLighting_{};
    bool initialized_ = false;
    static constexpr float SMOOTHING_FACTOR = 0.1f; // Lower = more smoothing
    
    void smoothLighting(LightingInfo& newInfo) {
        if (!initialized_) {
            currentLighting_ = newInfo;
            initialized_ = true;
            return;
        }
        
        // Exponential moving average for smooth transitions
        currentLighting_.brightness = lerp(currentLighting_.brightness, 
                                          newInfo.brightness, SMOOTHING_FACTOR);
        
        currentLighting_.ambientColor = glm::mix(currentLighting_.ambientColor, 
                                        newInfo.ambientColor, SMOOTHING_FACTOR);
        
        currentLighting_.lightDirection = glm::normalize(glm::mix(
                                            currentLighting_.lightDirection, newInfo.lightDirection, SMOOTHING_FACTOR
                                        ));
        
        currentLighting_.lightIntensity = lerp(currentLighting_.lightIntensity, 
                                              newInfo.lightIntensity, SMOOTHING_FACTOR);
        
        currentLighting_.contrast = lerp(currentLighting_.contrast, 
                                        newInfo.contrast, SMOOTHING_FACTOR);
    }
    
    float lerp(float a, float b, float t) {
        return a + (b - a) * t;
    }
};
