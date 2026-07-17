#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 2) in vec2 aTexCoords;
layout (location = 3) in vec4 aBoneIds;
layout (location = 4) in vec4 aWeights;
out vec2 TexCoords;
const int MAX_BONES = 100;
uniform mat4 finalBonesMatrices[MAX_BONES];
uniform mat4 lightSpaceMatrix;
uniform mat4 model;
void main() {
    vec4 total = vec4(0.0);
    for (int i = 0; i < 4; i++) {
        int b = int(aBoneIds[i]);
        if (b < 0) continue;
        total += (finalBonesMatrices[b] * vec4(aPos, 1.0)) * aWeights[i];
    }
    TexCoords = aTexCoords;
    gl_Position = lightSpaceMatrix * model * total;
}