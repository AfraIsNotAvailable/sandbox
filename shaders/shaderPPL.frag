#version 410 core

// INPUTS from Vertex Shader
in vec3 normalEye;
in vec4 vertPosEye;

// OUTPUT
out vec4 fColor;

// LIGHT UNIFORMS
uniform vec3 lightDir;
uniform vec3 lightAmbient;
uniform vec3 lightDiffuse;
uniform vec3 lightSpecular;

// MATERIAL UNIFORMS
uniform vec3 materialAmbient;
uniform vec3 materialDiffuse;
uniform vec3 materialSpecular;

float shininess = 32.0f;

void main()
{
    // Geometry Setup
    vec3 normalN = normalize(normalEye);
    vec3 lightDirN = normalize(lightDir);
    vec3 viewDir = normalize(- vertPosEye.xyz);
    vec3 reflectDir = normalize(reflect(-lightDirN, normalN));

    // Ambient Light (Light Component * Material Component)
    vec3 ambient = lightAmbient * materialAmbient;

    // Diffuse Light (Calculated using the dot product of Normal and Light Direction [5])
    float diffCoeff = max(dot(normalN, lightDirN), 0.0f);
    vec3 diffuse = diffCoeff * lightDiffuse * materialDiffuse;

    // Specular Light (Calculated using viewing direction and reflection vector [5, 6])
    float specCoeff = pow(max(dot(viewDir, reflectDir), 0.0f), shininess);
    vec3 specular = specCoeff * lightSpecular * materialSpecular;

    // Final Color Composition (Saturated at 1.0f [6])
    vec3 finalColor = min(ambient + diffuse + specular, 1.0f);

    fColor = vec4(finalColor, 1.0f);
}