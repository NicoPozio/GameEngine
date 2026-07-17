#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in vec4 aBoneIds;
layout (location = 4) in vec4 aWeights;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoords;

const int MAX_BONES = 100;
uniform mat4 finalBonesMatrices[MAX_BONES];
uniform mat4 model;
uniform mat3 normalMatrix;

layout(std140) uniform Camera {
    mat4 view;
    mat4 projection;
};

void main() {
    vec4 totalPosition = vec4(0.0);
    vec3 totalNormal   = vec3(0.0);
    for (int i = 0; i < 4; i++) {
        int b = int(aBoneIds[i]);
        if (b < 0) continue;
        float w = aWeights[i];
        mat4 bone = finalBonesMatrices[b];
        totalPosition += (bone * vec4(aPos, 1.0)) * w;
        totalNormal   += (mat3(bone) * aNormal) * w;
    }
    FragPos     = vec3(model * totalPosition);
    Normal      = normalMatrix * totalNormal;
    TexCoords   = aTexCoords;
    gl_Position = projection * view * vec4(FragPos, 1.0);
}