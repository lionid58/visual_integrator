#version 330 core
in vec2 uv;
out vec4 result;
uniform sampler2D imageMap, depthMap;
void main(){
    result = texture(imageMap, uv);
    gl_FragDepth = texture(depthMap, uv).r;
}
