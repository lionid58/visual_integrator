#version 330 core
in vec2 uv;
out vec4 color;
uniform sampler2D depthMap;
uniform samplerCube cubeMap;
uniform int source;
uniform int face;
uniform vec2 clipRange;

void main() {
    vec2 p = uv * 2.0 - 1.0;
    vec3 directions[6] = vec3[](
        vec3(1,-p.y,-p.x), vec3(-1,-p.y,p.x),
        vec3(p.x,1,p.y), vec3(p.x,-1,-p.y),
        vec3(p.x,-p.y,1), vec3(-p.x,-p.y,-1));
    float z = source == 1 ? texture(cubeMap, directions[face]).r : texture(depthMap, uv).r;
    if (source == 2)
        z = clipRange.x / mix(clipRange.y, clipRange.x, z);
    color = vec4(vec3(z), 1);
}
