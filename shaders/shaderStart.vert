#version 410 core

layout(location=0) in vec3 vPosition;
layout(location=1) in vec3 vNormal;
layout(location=2) in vec2 vTexCoords;

out vec3 fNormal;
out vec4 fPosEye;
out vec2 fTexCoords;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat3 normalMatrix;

// New uniform for outline expansion
uniform float outlineThickness; 

void main() 
{
    fTexCoords = vTexCoords;
    fPosEye = view * model * vec4(vPosition, 1.0f);
    fNormal = normalize(normalMatrix * vNormal);

    // Apply outline expansion (Inverted Hull method)
    vec3 pos = vPosition;
    if (outlineThickness > 0.0f) {
        pos += normalize(vNormal) * outlineThickness;
    }

    gl_Position = projection * view * model * vec4(pos, 1.0f);
}