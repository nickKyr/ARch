#pragma once

// Which texture unit each sampler uses. Every sampler has its own unit, and creating or updating a
// texture happens on kUpload, which no shader samples from. So uploading a texture can never change
// what a shader sees, whatever the order of the calls in a frame.
namespace TextureUnit {

inline constexpr int kCamera = 0;    // background.frag: cameraTex
inline constexpr int kDepth = 1;     // model_occlusion.frag: depthTexture
inline constexpr int kUpload = 15;   // scratch unit for glTexImage2D / glTexSubImage2D (GL 4.1 has >= 48)

}   // namespace TextureUnit
