#version 410 core

in vec3 FragPos;
in vec3 ViewPos;
in vec2 ScreenPos; // Screen space coordinates for depth lookup

out vec4 FragColor;

// Lighting uniforms
uniform vec3 lightDir;
uniform vec3 objectColor;
uniform float ambientStrength;
uniform float roomBrightness;
uniform vec3 cameraPosition;
uniform float specularStrength;
uniform float shininess;
uniform vec3 ambientColor;

// Occlusion uniforms
uniform sampler2D depthTexture;  // Real-world depth from camera
uniform float occlusionEnabled;  // 0 = off, 1 = on
uniform float occlusionThreshold; // How strict the occlusion is

// Virtual object depth
uniform mat4 view;
uniform mat4 projection;

void main() {
    // Calculate per-fragment normal
    vec3 dx = dFdx(FragPos);
    vec3 dy = dFdy(FragPos);
    vec3 normal = normalize(cross(dx, dy));
    
    // === OCCLUSION TEST ===
    if (occlusionEnabled > 0.5) {
        // Get screen coordinates (normalized device coordinates to texture coords)
        vec2 screenUV = gl_FragCoord.xy / vec2(1280.0, 720.0); // Use actual viewport size
        
        // Sample the real-world depth from camera
        float realWorldDepth = texture(depthTexture, screenUV).r;
        
        // Calculate virtual object's depth (distance from camera)
        vec4 viewSpace = view * vec4(FragPos, 1.0);
        float virtualDepth = -viewSpace.z; // Camera looks down -Z
        
        // Normalize virtual depth to [0, 1] range (assuming 0.1 to 5.0 meters)
        float normalizedVirtualDepth = clamp((virtualDepth - 0.1) / 4.9, 0.0, 1.0);
        
        // If real-world object is closer than virtual object, discard fragment
        if (realWorldDepth < normalizedVirtualDepth - occlusionThreshold) {
            discard; // Virtual object is occluded by real furniture
        }
        
        // Soft occlusion near boundaries
        float occlusionBlend = smoothstep(
            normalizedVirtualDepth - occlusionThreshold - 0.05,
            normalizedVirtualDepth - occlusionThreshold,
            realWorldDepth
        );
        
        if (occlusionBlend < 0.5) {
            discard;
        }
    }
    
    // === LIGHTING (same as before) ===
    vec3 ambient = ambientStrength * ambientColor * roomBrightness;
    
    vec3 norm = normalize(normal);
    vec3 lightDirection = normalize(-lightDir);
    float diff = max(dot(norm, lightDirection), 0.0);
    vec3 diffuse = diff * vec3(1.0);
    
    vec3 viewDir = normalize(ViewPos - FragPos);
    vec3 reflectDir = reflect(-lightDirection, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), shininess);
    vec3 specular = specularStrength * spec * vec3(1.0);
    
    float distanceFromMarker = length(FragPos);
    float shadowFactor = 1.0 - clamp(distanceFromMarker * 0.1, 0.0, 0.3);
    
    float groundOcclusion = smoothstep(0.0, 0.05, FragPos.y) * 0.3 + 0.7;
    
    float fresnel = pow(1.0 - max(dot(viewDir, norm), 0.0), 3.0);
    vec3 fresnelColor = vec3(0.1) * fresnel;
    
    vec3 result = (ambient + diffuse + specular) * objectColor * shadowFactor * groundOcclusion + fresnelColor;
    
    result = pow(result, vec3(1.0/2.2));
    
    FragColor = vec4(result, 1.0);
}
