#version 410 core
out vec4 FragColor;
in vec2 TexCoord;

uniform sampler2D cameraTex;

void main() {
    FragColor = texture(cameraTex, TexCoord);
}
