#pragma once
#include <iostream>
#include <vector>
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <opencv2/opencv.hpp>

#include "../src/vision/Camera.h"
#include "../src/vision/DepthEstimator.h"
#include "../src/render/Shader.h"
#include "../src/scene/Scene.h"

inline void checkDepthComparison(
    const Camera& camera,
    const Scene& scene,
    const DepthEstimator& depthEstimator,
    const glm::mat4& view,
    const glm::mat4& projection,
    const glm::mat4& markerTransform,
    const int frameCount,
    bool markerDetected,
    bool& markerDetectedBefore,
    float occlusionThreshold
){
    if (frameCount % 60 == 0) {
        if (markerDetected && !scene.objects().empty()) {
            
            std::cout << "\n========== DEPTH COMPARISON ==========" << std::endl;
            
            // Get cube position
            glm::vec3 cubePos = scene.objects()[0]->getWorldPosition();
            std::cout << "Cube world position: (" << cubePos.x << ", " 
                    << cubePos.y << ", " << cubePos.z << ")" << std::endl;
            
            // Calculate virtual depth (exactly as shader does)
            glm::vec4 viewSpace = view * glm::vec4(cubePos, 1.0f);
            float virtualDepthRaw = -viewSpace.z;
            float virtualDepthNormalized = glm::clamp((virtualDepthRaw - 0.1f) / 1.5f, 0.0f, 1.0f);
            
            std::cout << "Virtual depth (raw): " << virtualDepthRaw << " meters" << std::endl;
            std::cout << "Virtual depth (normalized): " << virtualDepthNormalized << std::endl;
            
            // Project to screen
            glm::vec4 clipSpace = projection * view * glm::vec4(cubePos, 1.0f);
            glm::vec3 ndc = glm::vec3(clipSpace) / clipSpace.w;
            
            int screenX = static_cast<int>((ndc.x * 0.5f + 0.5f) * camera.width());
            int screenY = static_cast<int>((1.0f - (ndc.y * 0.5f + 0.5f)) * camera.height());
            
            std::cout << "Screen position: (" << screenX << ", " << screenY << ")" << std::endl;
            
            // Check if in view
            bool inView = (screenX >= 0 && screenX < camera.width() && 
                        screenY >= 0 && screenY < camera.height());
            
            if (!inView) {
                std::cout << "⚠️  Cube is OUTSIDE camera view!" << std::endl;
                std::cout << "   NDC: (" << ndc.x << ", " << ndc.y << ", " << ndc.z << ")" << std::endl;
            } else {
                std::cout << "✓ Cube is in camera view" << std::endl;
                
                // Sample real depth
                const cv::Mat& depthMap = depthEstimator.getDepthMap();
                float realDepth = depthMap.at<float>(screenY, screenX);
                
                std::cout << "Real depth at cube location: " << realDepth << std::endl;
                std::cout << "Threshold: " << occlusionThreshold << std::endl;
                
                // The actual comparison
                float testValue = virtualDepthNormalized - occlusionThreshold;
                std::cout << "\nOcclusion test:" << std::endl;
                std::cout << "  if (" << realDepth << " < " << testValue << ")" << std::endl;
                std::cout << "  = if (" << realDepth << " < " << (virtualDepthNormalized - occlusionThreshold) << ")" << std::endl;
                
                bool shouldOcclude = realDepth < (virtualDepthNormalized - occlusionThreshold);
                
                if (shouldOcclude) {
                    std::cout << "  → TRUE: Cube SHOULD BE OCCLUDED" << std::endl;
                    std::cout << "  → Something in front of cube!" << std::endl;
                } else {
                    std::cout << "  → FALSE: Cube should be VISIBLE" << std::endl;
                    std::cout << "  → Nothing blocking cube" << std::endl;
                    
                    float difference = realDepth - virtualDepthNormalized;
                    std::cout << "  → Depth difference: " << difference << std::endl;
                    
                    if (difference < 0.05f) {
                        std::cout << "  → Very close! Try moving hand closer to camera" << std::endl;
                    }
                }
            }
            
            std::cout << "======================================\n" << std::endl;
        }
    }
    if (markerDetected) {
        if (!markerDetectedBefore) {
            std::cout << "✓ MARKER DETECTED! Cube should now be visible." << std::endl;
            markerDetectedBefore = true;
        }
        std::cout << "  Marker position: (" 
                << markerTransform[3][0] << ", "
                << markerTransform[3][1] << ", "
                << markerTransform[3][2] << ")" << std::endl;
    } 
    else {
        if (markerDetectedBefore) {
            std::cout << "✗ Marker lost. Please show the marker to the camera." << std::endl;
            markerDetectedBefore = false;
        } 
        else {
            std::cout << "  Searching for marker..." << std::endl;
        }
    }
}


inline void checkShaderUniform(const Shader& shader){
    // Right after creating shader
    std::cout << "\n========== SHADER CHECK ==========" << std::endl;
    std::cout << "Model shader program ID: " << shader.getID() << std::endl;

    // Try to get all required uniforms
    const char* requiredUniforms[] = {
        "model", "view", "projection",
        "occlusionEnabled", "depthTexture", "occlusionThreshold",
        "lightDir", "objectColor", "cameraPosition"
    };

    bool allFound = true;
    for (const char* name : requiredUniforms) {
        GLint loc = glGetUniformLocation(shader.getID(), name);
        if (loc == -1) {
            std::cout << "❌ Missing uniform: " << name << std::endl;
            allFound = false;
        } else {
            std::cout << "✓ Found uniform: " << name << " at location " << loc << std::endl;
        }
    }

    if (!allFound) {
        std::cout << "\n⚠️  WARNING: Some uniforms are missing!" << std::endl;
        std::cout << "   Check you're using model_occlusion.frag, not model.frag" << std::endl;
    }

    std::cout << "==================================\n" << std::endl;
}

inline void checkDepthTexture(const int frameCount, const DepthEstimator& depthEstimator){
    if (frameCount % 30 == 0) {
        std::cout << "\n========== DEPTH TEXTURE CHECK ==========" << std::endl;
        
        GLuint texID = depthEstimator.getDepthTexture();
        std::cout << "Depth texture ID: " << texID << std::endl;
        
        if (texID == 0) {
            std::cout << "❌ ERROR: Depth texture was never created!" << std::endl;
        }
        
        // Check if it's actually bound to unit 1
        glActiveTexture(GL_TEXTURE1);
        GLint currentTex;
        glGetIntegerv(GL_TEXTURE_BINDING_2D, &currentTex);
        std::cout << "Texture bound to unit 1: " << currentTex << std::endl;
        
        if (currentTex == 0) {
            std::cout << "❌ ERROR: Nothing bound to texture unit 1!" << std::endl;
        }
        else if (static_cast<GLuint>(currentTex) != texID) {
            std::cout << "⚠️  WARNING: Different texture bound (" << currentTex << " vs " << texID << ")" << std::endl;
        }
        else {
            std::cout << "✓ Correct texture is bound" << std::endl;
        }
        
        // Check texture size
        glBindTexture(GL_TEXTURE_2D, texID);
        GLint width, height;
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_WIDTH, &width);
        glGetTexLevelParameteriv(GL_TEXTURE_2D, 0, GL_TEXTURE_HEIGHT, &height);
        std::cout << "GPU texture size: " << width << "x" << height << std::endl;
        
        if (width == 0 || height == 0) {
            std::cout << "❌ ERROR: Texture has no size!" << std::endl;
        }
        
        std::cout << "========================================\n" << std::endl;
    }
}

inline void checkOcclusionStatus(
    const int frameCount, 
    const Shader& shader,
    const Camera& camera,
    const Scene& scene,
    const DepthEstimator& depthEstimator,
    const glm::mat4& view,
    bool occlusionEnabled, 
    float occlusionThreshold
){
    if (frameCount % 30 == 0) {  // Every 30 frames
        std::cout << "\n========== OCCLUSION STATUS ==========" << std::endl;
        std::cout << "occlusionEnabled variable: " << occlusionEnabled << std::endl;
        std::cout << "occlusionThreshold: " << occlusionThreshold << std::endl;
        
        // Check what shader sees
        shader.use();
        
        GLfloat actualValue;
        GLint location = glGetUniformLocation(shader.getID(), "occlusionEnabled");
        
        if (location == -1) {
            std::cout << "❌ ERROR: 'occlusionEnabled' uniform NOT FOUND in shader!" << std::endl;
            std::cout << "   → Check shader file has 'uniform float occlusionEnabled;'" << std::endl;
        } else {
            glGetUniformfv(shader.getID(), location, &actualValue);
            std::cout << "✓ occlusionEnabled uniform location: " << location << std::endl;
            std::cout << "✓ Actual value in shader: " << actualValue << std::endl;
        }
        
        location = glGetUniformLocation(shader.getID(), "depthTexture");
        if (location == -1) {
            std::cout << "❌ ERROR: 'depthTexture' uniform NOT FOUND in shader!" << std::endl;
        } else {
            std::cout << "✓ depthTexture uniform location: " << location << std::endl;
        }
        
        location = glGetUniformLocation(shader.getID(), "view");
        if (location == -1) {
            std::cout << "❌ ERROR: 'view' uniform NOT FOUND in shader!" << std::endl;
        }
        
        location = glGetUniformLocation(shader.getID(), "projection");
        if (location == -1) {
            std::cout << "❌ ERROR: 'projection' uniform NOT FOUND in shader!" << std::endl;
        }
        std::cout << "======================================\n" << std::endl;

        // 1. Check marker
        glm::mat4 markerTransform;
        if (camera.getMarkerTransform(markerTransform)) {
            std::cout << "✓ Marker detected" << std::endl;
            
            // 2. Check cube position
            if (!scene.objects().empty()) {
                glm::vec3 cubePos = scene.objects()[0]->getWorldPosition();
                std::cout << "  Cube at: (" << cubePos.x << ", " 
                        << cubePos.y << ", " << cubePos.z << ")" << std::endl;
            }
            
            // 3. Check depth map
            const cv::Mat& depthMap = depthEstimator.getDepthMap();
            double minD, maxD;
            cv::minMaxLoc(depthMap, &minD, &maxD);
            std::cout << "  Depth range: " << minD << " - " << maxD << std::endl;
            glm::vec3 cubePos = scene.objects()[0]->getWorldPosition();

            glm::vec4 viewSpace = view * glm::vec4(cubePos, 1.0f);
            float virtualDepth = -viewSpace.z;
            float normalized = (virtualDepth - 0.1f) / 4.9f;

            std::cout << "  Virtual depth: " << virtualDepth << " → normalized: " << normalized << std::endl;
        } else {
            std::cout << "✗ No marker - show marker to camera!" << std::endl;
        }
    }
}