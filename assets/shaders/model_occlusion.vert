#version 410 core

layout(location = 0) in vec3 aPos;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

out vec3 FragPos;
out vec3 ViewPos;
out vec2 ScreenPos;

void main() {
    // Transform vertex position to world space
    FragPos = vec3(model * vec4(aPos, 1.0));
    
    // Camera position in world space
    mat4 invView = inverse(view);
    ViewPos = vec3(invView[3][0], invView[3][1], invView[3][2]);
    
    // Calculate final position
    gl_Position = projection * view * model * vec4(aPos, 1.0);
    
    // Screen space position for depth lookup
    // Convert from clip space [-1,1] to texture coords [0,1]
    ScreenPos = (gl_Position.xy / gl_Position.w) * 0.5 + 0.5;
}
