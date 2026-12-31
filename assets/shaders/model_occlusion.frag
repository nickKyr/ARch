#version 410 core

in vec3 FragPos;            // world-space position (world = marker frame, Y-up)

out vec4 FragColor;

// Lighting (all colours LINEAR)
uniform vec3 lightDir;          // world space, direction the light travels
uniform float keyStrength;      // directional light intensity
uniform vec3 objectColor;       // linear albedo
uniform float ambientStrength;  // multiplier on the measured ambient colour
uniform vec3 ambientColor;      // mean linear colour of the room (already carries its brightness)
uniform vec3 cameraPosition;
uniform float specularStrength;
uniform float shininess;

// Occlusion
uniform sampler2D depthTexture;     // real scene depth in METRES, stored top-down
uniform bool occlusionEnabled;
uniform float occlusionThreshold;   // metres

// Matrices
uniform mat4 view;

// The viewport the image is drawn in, in framebuffer pixels (not camera pixels: differs on Retina).
// With bars around the image the viewport does not start at (0, 0).
uniform vec2 viewportOrigin;
uniform vec2 resolution;   // viewport size

void main() {
    // Flat per-face normal from screen-space derivatives
    vec3 dx = dFdx(FragPos);
    vec3 dy = dFdy(FragPos);
    vec3 normal = normalize(cross(dx, dy));

    // Occlusion test: both depths are metres along the camera axis
    if (occlusionEnabled) {
        vec2 screenUV = (gl_FragCoord.xy - viewportOrigin) / resolution; // 0..1, origin bottom-left
        screenUV.y = 1.0 - screenUV.y;                // depth map is stored top-down

        float realDepth = texture(depthTexture, screenUV).r;
        float virtualDepth = -(view * vec4(FragPos, 1.0)).z;   // camera looks down -Z

        // Real surface is clearly in front of the virtual fragment: hide it
        if (realDepth < virtualDepth - occlusionThreshold) {
            discard;
        }
    }

    // Lighting
    vec3 ambient = ambientStrength * ambientColor;

    vec3 toLight = normalize(-lightDir);
    float diff = max(dot(normal, toLight), 0.0);
    vec3 diffuse = keyStrength * diff * vec3(1.0);

    vec3 viewDir = normalize(cameraPosition - FragPos);
    vec3 reflectDir = reflect(-toLight, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), shininess);
    vec3 specular = keyStrength * specularStrength * spec * vec3(1.0);   // white highlight

    // Fake contact shadow near the marker plane (y = 0)
    float groundOcclusion = smoothstep(0.0, 0.05, FragPos.y) * 0.3 + 0.7;

    // Rim highlight
    float fresnel = pow(1.0 - max(dot(viewDir, normal), 0.0), 3.0);
    vec3 fresnelColor = vec3(0.04) * fresnel;

    vec3 result = (ambient + diffuse) * objectColor * groundOcclusion + specular + fresnelColor;

    // Linear -> sRGB for display (the camera background is sRGB already)
    result = pow(clamp(result, 0.0, 1.0), vec3(1.0 / 2.2));

    FragColor = vec4(result, 1.0);
}
