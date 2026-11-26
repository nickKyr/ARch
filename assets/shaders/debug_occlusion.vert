in vec3 FragPos;
in vec3 Normal;

uniform sampler2D depthTexture;
uniform float occlusionEnabled;
uniform float occlusionThreshold;
uniform mat4 view;
uniform mat4 projection;

out vec4 FragColor;

void main() {
    vec2 screenUV = gl_FragCoord.xy / vec2(1280.0, 720.0);

    // TEST 1: Is occlusion enabled?
    if (occlusionEnabled < 0.5) {
        // Occlusion disabled - show GREEN
        FragColor = vec4(0.0, 1.0, 0.0, 1.0);
        return;
    }

    // TEST 2: Can we read depth texture?
    float realDepth = texture(depthTexture, screenUV).r;

    if (realDepth < 0.001) {
        // Depth texture empty or not bound - show MAGENTA
        FragColor = vec4(1.0, 0.0, 1.0, 1.0);
        return;
    }

    // TEST 3: Calculate virtual depth
    vec4 viewSpace = view * vec4(FragPos, 1.0);
    float virtualDepth = -viewSpace.z;
    float normalizedVirtualDepth = clamp((virtualDepth - 0.1) / 1.5, 0.0, 1.0);

    // TEST 4: Show occlusion decision
    if (realDepth < normalizedVirtualDepth - occlusionThreshold) {
        // Should be OCCLUDED - show RED
        FragColor = vec4(1.0, 0.0, 0.0, 1.0);
        return;
    } else {
        // NOT occluded - show depth as grayscale
        FragColor = vec4(vec3(realDepth), 1.0);
        return;
    }
}
