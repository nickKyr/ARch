#version 410 core

in vec3 FragPos;
in vec3 Normal;
in vec3 ViewPos;

out vec4 FragColor;

// Lighting uniforms
uniform vec3 lightDir;           // Main directional light (e.g., sun/ceiling light)
uniform vec3 objectColor;        // Base color of the object
uniform float ambientStrength;   // How much ambient light
uniform float roomBrightness;    // Overall room brightness (0-1)
uniform vec3 cameraPosition;     // Camera position in world space

// Advanced lighting parameters
uniform float specularStrength;  // How shiny the object is
uniform float shininess;         // Specular highlight size
uniform vec3 ambientColor;       // Color of ambient light (room lighting)

void main() {
    // Calculate per-fragment normal (for cube faces)
    vec3 dx = dFdx(FragPos);
    vec3 dy = dFdy(FragPos);
    vec3 normal = normalize(cross(dx, dy));
    
    // === 1. AMBIENT LIGHTING (Room illumination) ===
    // This simulates the general light bouncing around the room
    vec3 ambient = ambientStrength * ambientColor * roomBrightness;
    
    // === 2. DIFFUSE LIGHTING (Main light source) ===
    // This is your main directional light (ceiling lights, window, etc.)
    vec3 norm = normalize(normal);
    vec3 lightDirection = normalize(-lightDir);
    float diff = max(dot(norm, lightDirection), 0.0);
    vec3 diffuse = diff * vec3(1.0);
    
    // === 3. SPECULAR LIGHTING (Shiny highlights) ===
    // Makes the object look more realistic with highlights
    vec3 viewDir = normalize(ViewPos - FragPos);
    vec3 reflectDir = reflect(-lightDirection, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), shininess);
    vec3 specular = specularStrength * spec * vec3(1.0);
    
    // === 4. SOFT SHADOWS (Distance-based darkening) ===
    // Objects further from the marker get slightly darker
    float distanceFromMarker = length(FragPos);
    float shadowFactor = 1.0 - clamp(distanceFromMarker * 0.1, 0.0, 0.3);
    
    // === 5. GROUND OCCLUSION ===
    // Simulate soft shadow where object meets the ground (marker)
    float groundOcclusion = smoothstep(0.0, 0.05, FragPos.y) * 0.3 + 0.7;
    
    // === 6. FRESNEL EFFECT (Edge lighting) ===
    // Makes edges slightly brighter (more realistic)
    float fresnel = pow(1.0 - max(dot(viewDir, norm), 0.0), 3.0);
    vec3 fresnelColor = vec3(0.1) * fresnel;
    
    // === COMBINE ALL LIGHTING ===
    vec3 result = (ambient + diffuse + specular) * objectColor * shadowFactor * groundOcclusion + fresnelColor;
    
    // Apply gamma correction for more realistic colors
    result = pow(result, vec3(1.0/2.2));
    
    FragColor = vec4(result, 1.0);
}
