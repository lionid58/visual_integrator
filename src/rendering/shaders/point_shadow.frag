#version 330 core
in vec3 FragPos;

uniform vec3 lightPos;
uniform float farPlane;

void main() {
    // Записываем линейное расстояние в диапазоне [0, 1]
    gl_FragDepth = length(FragPos - lightPos) / farPlane;
}