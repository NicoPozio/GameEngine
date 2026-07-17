#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aColor;

out vec3 vertexColor;

layout(std140) uniform Camera {
    mat4 view;
    mat4 projection;
};

void main() {
    vertexColor = aColor;
    gl_Position = projection * view * vec4(aPos, 1.0);
}