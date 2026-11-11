#version 410 core

layout(location = 0) in vec3 aPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 FragPos;
out vec3 Normal;
out vec3 ViewPos;

void main() {
    // Transform vertex position to world space
    FragPos = vec3(model * vec4(aPos, 1.0));
    
    // Calculate normal in world space
    // For a cube, we need per-face normals
    // We'll calculate this in fragment shader for simplicity
    
    // Camera position in world space (inverse of view matrix)
    mat4 invView = inverse(view);
    ViewPos = vec3(invView[3][0], invView[3][1], invView[3][2]);
    
    gl_Position = projection * view * model * vec4(aPos, 1.0);
}
