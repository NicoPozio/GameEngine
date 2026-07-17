#version 330 core
in vec2 TexCoords;
uniform sampler2D diffuse;
uniform bool useAlphaCutout;
void main() {
    if (useAlphaCutout && texture(diffuse, TexCoords).a < 0.5) discard;
}