#version 330 core

in vec3 Color;
in vec3 FragPos;
in vec3 Normal;
out vec4 FragColor;

// --- БАЗОВЫЕ ПАРАМЕТРЫ ---
uniform float AmbientLight;
uniform vec3 viewPos;
uniform float diffuseStrength;
uniform float specularStrength;
uniform float shininess;

// --- ФЛАГИ АКТИВНОСТИ ---
uniform bool useSun;
uniform bool useLamp;
uniform bool useSpotlight;

// --- КАРТЫ ТЕНЕЙ ---
uniform sampler2DShadow shadowMapSun;
uniform sampler2DShadow shadowMapSpot;

// --- СТРУКТУРЫ ИСТОЧНИКОВ СВЕТА ---
struct DirLight {
    vec3 direction;
    vec3 color;
    mat4 lightSpaceMatrix;
};
uniform DirLight dirLight;

struct PointLight {
    vec3 position;
    vec3 color;
    mat4 lightSpaceMatrix;
};
uniform PointLight pointLight;

struct SpotLight {
    vec3 position;
    vec3 direction;
    float cutOff;
    float outerCutOff;
    vec3 color;
    mat4 lightSpaceMatrix;
};
uniform SpotLight spotLight;


// --- ВСПОМОГАТЕЛЬНЫЕ ФУНКЦИИ ---

vec3 CalcDiffuse(vec3 lightDir, vec3 normal, vec3 lightColor) {
    return diffuseStrength * max(dot(normal, lightDir), 0.0) * lightColor;
}

vec3 CalcSpecular(vec3 lightDir, vec3 normal, vec3 viewDir, vec3 lightColor) {
    vec3 reflectDir = reflect(-lightDir, normal);
    return specularStrength * pow(max(dot(viewDir, reflectDir), 0.0), shininess) * lightColor;
}

float CalcAttenuation(float dist) {
    return 1.0 / (1.0 + 0.09 * dist + 0.032 * (dist * dist));
}

uniform samplerCube shadowMapLamp;
uniform float pointShadowFarPlane;
uniform int debugView, debugLight;
uniform bool disableShadows, wire;
uniform float sunWidth, spotWidth;

struct ShadowSettings {
    vec3 biasRadius; // depth bias, normal offset (texels), radius (texels)
    bool rpdb;
    bool poisson;
};
uniform ShadowSettings settings[3];

const vec2 disk[16] = vec2[](
    vec2(-.94,-.39), vec2(.94,-.77), vec2(-.09,-.93), vec2(.34,.29),
    vec2(-.91,.46), vec2(-.81,-.87), vec2(-.38,.28), vec2(.97,.75),
    vec2(.44,-.98), vec2(.54,-.47), vec2(-.26,-.41), vec2(.79,.19),
    vec2(-.24,1), vec2(-.81,.91), vec2(.20,.79), vec2(.14,-.14)
);

int sampleCount(ShadowSettings s) {
    return s.biasRadius.z == 0.0 ? 1 : (s.poisson ? 16 : 25);
}

vec2 tap(ShadowSettings s, int i) {
    vec2 offset = s.poisson ? disk[i] * .8 : vec2(i % 5 - 2, i / 5 - 2) * .5;
    return offset * s.biasRadius.z;
}

float normalOffset(vec3 n, vec3 l, float texel, ShadowSettings s) {
    float cosine = clamp(dot(n, l), 0.0, 1.0);
    return s.biasRadius.y * texel * sqrt(1.0 - cosine * cosine);
}

// Compute derivatives in uniform control flow, before any per-fragment rejection.
vec2 depthGradient(vec3 p) {
    vec3 x = dFdx(p), y = dFdy(p);
    float det = x.x*y.y - y.x*x.y;
    if (abs(det) <= max(1e-20, 1e-5 * length(x.xy) * length(y.xy))) return vec2(0);
    vec2 g = vec2(x.z*y.y - x.y*y.z, x.x*y.z - x.z*y.x) / det;
    return any(isnan(g)) || any(isinf(g)) ? vec2(0) : g;
}

float visibility2D(mat4 matrix, sampler2DShadow map, vec3 n, vec3 l, int index) {
    ShadowSettings s = settings[index];
    vec2 size = vec2(textureSize(map, 0));
    vec4 clip = matrix * vec4(FragPos, 1);
    vec3 original = clip.xyz / max(clip.w, 1e-6) * .5 + .5;
    vec2 gradient = s.rpdb ? depthGradient(original) : vec2(0);
    float width = index == 0 ? sunWidth : spotWidth * clip.w;
    vec3 pos = FragPos + n * normalOffset(n, l, width / size.x, s);
    vec4 shifted = matrix * vec4(pos, 1);
    if (clip.w <= 0.0 || shifted.w <= 0.0) return 1.0;
    vec3 p = shifted.xyz / shifted.w * .5 + .5;
    if (any(lessThan(p, vec3(0))) || any(greaterThan(p, vec3(1)))) return 1.0;

    float sum = 0.0;
    int count = sampleCount(s);
    for (int i = 0; i < count; ++i) {
        vec2 uv = p.xy + tap(s, i) / size;
        if (s.rpdb) uv = (floor(uv * size) + .5) / size;
        float z = p.z + dot(gradient, uv - p.xy) - s.biasRadius.x;
        sum += texture(map, vec3(uv, z));
    }
    return sum / float(count);
}

float visibilityCube(vec3 n, vec3 l) {
    ShadowSettings s = settings[1];
    vec3 ray = FragPos - pointLight.position;
    vec3 a = abs(ray);
    float texel = 2.0 * max(a.x, max(a.y, a.z)) / float(textureSize(shadowMapLamp, 0).x);
    ray += n * normalOffset(n, l, texel, s);
    float depth = length(ray);
    if (depth < 1e-6 || depth >= pointShadowFarPlane) return 1.0;
    vec3 axis = ray / depth;
    vec3 u = normalize(cross(abs(axis.y) < .99 ? vec3(0,1,0) : vec3(1,0,0), axis));
    vec3 v = cross(axis, u);
    float sum = 0.0;
    int count = sampleCount(s);
    for (int i = 0; i < count; ++i) {
        vec2 delta = tap(s, i) * texel;
        float z = texture(shadowMapLamp, ray + u*delta.x + v*delta.y).r * pointShadowFarPlane;
        sum += step(depth - texel * s.biasRadius.x, z);
    }
    return sum / float(count);
}

vec3 lightDirection(int i) {
    if (i == 0) return normalize(dirLight.direction);
    vec3 d = (i == 1 ? pointLight.position : spotLight.position) - FragPos;
    return d / max(length(d), 1e-6);
}

float visibility(int i, vec3 n, vec3 l) {
    if (i == 0) return visibility2D(dirLight.lightSpaceMatrix, shadowMapSun, n, l, i);
    if (i == 1) return visibilityCube(n, l);
    return visibility2D(spotLight.lightSpaceMatrix, shadowMapSpot, n, l, i);
}

vec3 directLight(int i, vec3 n, vec3 viewDir, vec3 color) {
    vec3 l = lightDirection(i);
    float amount = disableShadows ? 1.0 : visibility(i, n, l);
    if (dot(n, l) <= 0.0) return vec3(0);
    if (i > 0) amount *= CalcAttenuation(length((i == 1 ? pointLight.position : spotLight.position) - FragPos));
    if (i == 2) {
        float theta = dot(l, normalize(-spotLight.direction));
        float width = max(spotLight.cutOff - spotLight.outerCutOff, 1e-6);
        amount *= clamp((theta - spotLight.outerCutOff) / width, 0.0, 1.0);
    }
    return amount * (Color * CalcDiffuse(l, n, color) + CalcSpecular(l, n, viewDir, color));
}

vec3 angleColor(float angle) {
    if (angle < 15.0) return vec3(0, angle / 15.0, 0);
    if (angle < 45.0) return vec3((angle - 15.0) / 30.0, 1, 0);
    return vec3(1, max(0.0, (90.0 - angle) / 45.0), 0);
}

void main() {
    if (wire) { FragColor = vec4(.05,.85,1,1); return; }
    vec3 ns = normalize(Normal);
    float side = gl_FrontFacing ? 1.0 : -1.0;
    vec3 ng = normalize(cross(dFdx(FragPos), dFdy(FragPos))) * side;
    vec3 n = ns * side;
    vec3 result;
    if (debugView == 1) result = ns * .5 + .5;
    else if (debugView == 2) result = ng * .5 + .5;
    else if (debugView == 3) result = vec3(max(dot(n, lightDirection(debugLight)), 0.0));
    else if (debugView == 4) result = vec3(visibility(debugLight, n, lightDirection(debugLight)));
    else if (debugView == 6) result = angleColor(degrees(acos(clamp(dot(ng,ns), -1.0, 1.0))));
    else {
        vec3 viewDir = normalize(viewPos - FragPos);
        result = AmbientLight * Color;
        if (useSun) result += directLight(0, n, viewDir, dirLight.color);
        if (useLamp) result += directLight(1, n, viewDir, pointLight.color);
        if (useSpotlight) result += directLight(2, n, viewDir, spotLight.color);
    }
    FragColor = vec4(result, 1);
}
