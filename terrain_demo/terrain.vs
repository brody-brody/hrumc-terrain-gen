#version 330 core

// per vertex inputs from the vbo
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec3 aColor;
layout(location = 2) in float aFlat;

uniform mat4 uMVP;

out vec3 vColor;
// passed in world space pos for fragment shader derivatives
out vec3 vPos;
// skirt faces have hardcoded normals
out float vFlat;

void main()
{
    gl_Position = uMVP * vec4(aPos, 1.0);
    
    vColor = aColor;
    vPos = aPos;
    vFlat = aFlat;
}