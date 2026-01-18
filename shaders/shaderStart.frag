#version 410 core

in vec3 fNormal;
in vec4 fPosEye;
in vec2 fTexCoords;
in vec4 fPosLightSpace; // Received from vertex shader

out vec4 fColor;

// --- Uniforms ---
uniform vec3 lightDir;       
uniform vec3 lightColor;
uniform vec3 pointLightPos;  
uniform vec3 pointLightColor;
uniform vec3 spotLightPos;   
uniform vec3 spotLightDir;   
uniform vec3 spotLightColor;
uniform float spotLightCutOff;      
uniform float spotLightOuterCutOff; 
uniform int enableSpotLight;

uniform sampler2D diffuseTexture; 
uniform sampler2D shadowMap; // New Texture: Depth Map
uniform int useTexture;
uniform int enableFog;
uniform vec3 fogColor;

uniform int isUnlit;       
uniform vec3 unifiedColor; 
uniform vec3 objectColor;

// Constants
float ambientStrength = 0.5f;
float specularStrength = 0.8f;
float shininess = 32.0f;
float constant = 1.0f;
float linear = 0.045f;
float quadratic = 0.0075f;

// --- Shadow Calculation ---
float calcShadow(vec4 fragPosLightSpace, vec3 normal, vec3 lightDir)
{
    // Perform perspective divide
    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    // Transform to [0,1] range
    projCoords = projCoords * 0.5 + 0.5;
    
    // Keep the shadow at 0.0 when outside the far_plane region of the light's frustum.
    if(projCoords.z > 1.0) return 0.0;

    float currentDepth = projCoords.z;
    
    // Bias to prevent shadow acne
    float bias = max(0.005 * (1.0 - dot(normal, lightDir)), 0.0005);

    // PCF (Percentage-closer filtering) for softer edges
    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for(int x = -1; x <= 1; ++x)
    {
        for(int y = -1; y <= 1; ++y)
        {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r; 
            shadow += (currentDepth - bias > pcfDepth) ? 1.0 : 0.0;        
        }    
    }
    shadow /= 9.0;

    return shadow;
}

vec3 calcDirectionalLight(vec3 normal, vec3 viewDir, vec3 color, float shadow) {
    vec3 lightDirN = normalize(lightDir);
    float diff = max(dot(normal, lightDirN), 0.0f);
    vec3 halfVector = normalize(lightDirN + viewDir);
    float spec = pow(max(dot(normal, halfVector), 0.0f), shininess);
    
    vec3 ambient  = ambientStrength * lightColor;
    vec3 diffuse  = diff * lightColor;
    vec3 specular = spec * specularStrength * lightColor;
    
    // Apply Shadow: (1.0 - shadow) affects Diffuse and Specular, but not Ambient
    return (ambient + (1.0 - shadow) * (diffuse + specular)) * color;
}

vec3 calcPointLight(vec3 normal, vec3 fragPos, vec3 viewDir, vec3 color) {
    vec3 lightDir = normalize(pointLightPos - fragPos);
    float distance = length(pointLightPos - fragPos);
    float attenuation = 1.0 / (constant + linear * distance + quadratic * (distance * distance));
    float diff = max(dot(normal, lightDir), 0.0f);
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0f), shininess);
    vec3 diffuse  = diff * pointLightColor;
    vec3 specular = spec * specularStrength * pointLightColor;
    return (diffuse + specular) * color * attenuation;
}

vec3 calcSpotLight(vec3 normal, vec3 fragPos, vec3 viewDir, vec3 color) {
    vec3 lightDir = normalize(spotLightPos - fragPos); 
    float theta = dot(lightDir, normalize(-spotLightDir)); 
    float epsilon = spotLightCutOff - spotLightOuterCutOff;
    float intensity = clamp((theta - spotLightOuterCutOff) / epsilon, 0.0, 1.0);
    float diff = max(dot(normal, lightDir), 0.0f);
    vec3 reflectDir = reflect(-lightDir, normal);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0f), shininess);
    float distance = length(spotLightPos - fragPos);
    float spotLinear = 0.02f;
    float spotQuad = 0.002f;
    float attenuation = 1.0 / (constant + spotLinear * distance + spotQuad * (distance * distance));
    vec3 diffuse  = diff * spotLightColor * intensity;
    vec3 specular = spec * specularStrength * spotLightColor * intensity;
    return (diffuse + specular) * color * attenuation * 2.0f;
}

void main() 
{
    if (isUnlit == 1) {
        fColor = vec4(unifiedColor, 1.0f);
        return;
    }

    vec3 viewDir = normalize(-fPosEye.xyz);
    vec3 normal = normalize(fNormal);
    vec3 baseColor = objectColor; 
    
    if (useTexture == 1) {
        vec4 texColor = texture(diffuseTexture, fTexCoords);
        if(texColor.a < 0.1) discard;
        baseColor = texColor.rgb;
    }

    // Shadow Calculation
    float shadow = calcShadow(fPosLightSpace, normal, normalize(lightDir));

    vec3 result = calcDirectionalLight(normal, viewDir, baseColor, shadow);
    result += calcPointLight(normal, fPosEye.xyz, viewDir, baseColor);

    if (enableSpotLight == 1) {
        result += calcSpotLight(normal, fPosEye.xyz, viewDir, baseColor);
    }

    if (enableFog == 1) {
        float fogDensity = 0.02f;
        float fragmentDistance = length(fPosEye.xyz);
        float fogFactor = exp(-pow(fragmentDistance * fogDensity, 2));
        fogFactor = clamp(fogFactor, 0.0f, 1.0f);
        result = mix(fogColor, result, fogFactor);
    }

    fColor = vec4(result, 1.0f);
}