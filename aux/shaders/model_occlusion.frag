#version 410 core

in vec3 FragPos;            // world-space position (world = marker frame, Y-up)

out vec4 FragColor;

// Lighting
uniform vec3 lightDir;
uniform vec3 objectColor;
uniform float ambientStrength;
uniform float roomBrightness;
uniform vec3 cameraPosition;
uniform float specularStrength;
uniform float shininess;
uniform vec3 ambientColor;

// Occlusion
uniform sampler2D depthTexture;     // estimated real-world depth, stored top-down
uniform float occlusionEnabled;     // 0 = off, 1 = on
uniform float occlusionThreshold;

// Matrices
uniform mat4 view;
uniform mat4 projection;
uniform vec2 resolution;

// Framebuffer size in pixels (not camera size: differs on Retina)
uniform vec2 resolution;

void main() {
    // Flat per-face normal from screen-space derivatives
    vec3 dx = dFdx(FragPos);
    vec3 dy = dFdy(FragPos);
    vec3 normal = normalize(cross(dx, dy));

    // Occlusion test
    if (occlusionEnabled > 0.5) {
        vec2 screenUV = gl_FragCoord.xy / resolution; // 0..1, origin bottom-left
        screenUV.y = 1.0 - screenUV.y;                // depth map is stored top-down

        float realWorldDepth = texture(depthTexture, screenUV).r;

        vec4 viewSpace = view * vec4(FragPos, 1.0);
        float virtualDepth = -viewSpace.z;            // camera looks down -Z

        // Normalize to [0, 1] (assumes objects 0.1–1.6 m from the camera; keep in sync with mainDebugger.h)
        float normalizedVirtualDepth = clamp((virtualDepth - 0.1) / 1.5, 0.0, 1.0);

        // Real surface is closer than the virtual fragment: hide it
        if (realWorldDepth < normalizedVirtualDepth - occlusionThreshold) {
            discard;
        }
    }

    // Lighting
    vec3 ambient = ambientStrength * ambientColor * roomBrightness;

    vec3 lightDirection = normalize(-lightDir);
    float diff = max(dot(normal, lightDirection), 0.0);
    vec3 diffuse = diff * vec3(1.0);

    vec3 viewDir = normalize(cameraPosition - FragPos);
    vec3 reflectDir = reflect(-lightDirection, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), shininess);
    vec3 specular = specularStrength * spec * vec3(1.0);

    // Slight darkening with distance from the marker origin
    float distanceFromMarker = length(FragPos);
    float shadowFactor = 1.0 - clamp(distanceFromMarker * 0.1, 0.0, 0.3);

    // Fake contact shadow near the marker plane (y = 0)
    float groundOcclusion = smoothstep(0.0, 0.05, FragPos.y) * 0.3 + 0.7;

    // Rim highlight
    float fresnel = pow(1.0 - max(dot(viewDir, normal), 0.0), 3.0);
    vec3 fresnelColor = vec3(0.1) * fresnel;

    vec3 result = (ambient + diffuse + specular) * objectColor * shadowFactor * groundOcclusion
                + fresnelColor;

    // Gamma correction
    result = pow(result, vec3(1.0 / 2.2));

    FragColor = vec4(result, 1.0);
}