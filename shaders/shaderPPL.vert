#version 410 core
layout(location=0) in vec3 vPosition;
layout(location=1) in vec3 vNormal;
//matrices
uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;
uniform mat3 normalMatrix;
// Output geometry info to fragment shader
out vec3 normalEye;
out vec4 vertPosEye;
void main()
{
    // Compute Eye-space Normal
    normalEye = normalize(normalMatrix * vNormal);
    // Compute Eye-space Position
    vertPosEye = view * model * vec4(vPosition, 1.0f);
    // Transform vertex
    gl_Position = projection * vertPosEye;
}