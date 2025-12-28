#version 410 core
in vec3 Normal;
out vec4 FragColor;

uniform vec3 lightDir;

void main() {
    // float diff = max(dot(normalize(Normal), -lightDir), 0.0);
    // vec3 color = vec3(0.6, 0.4, 0.3) * diff + vec3(0.1);
    // FragColor = vec4(color, 1.0);
    FragColor = vec4(0.1, 0.8, 0.3, 1.0); // green cube
}
