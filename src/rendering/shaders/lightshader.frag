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
uniform sampler2D shadowMapSun;
uniform sampler2D shadowMapSpot;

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

// Возвращает 1.0, если точка в тени, и 0.0, если освещена
float CalcShadow(mat4 lightSpaceMatrix, sampler2D shadowMap, vec3 normal, vec3 lightDir) {
    float cosTheta = dot(normal, lightDir);
    // Грань отвёрнута от источника — прямой свет на неё не падает
    if (cosTheta <= 0.0)
        return 1.0;

    // Смещение в мировых координатах работает одинаково на любом расстоянии
    float normalOffset = mix(0.015, 0.002, cosTheta);
    vec4 fragPosLightSpace = lightSpaceMatrix * vec4(FragPos + normal * normalOffset, 1.0);

    vec3 projCoords = fragPosLightSpace.xyz / fragPosLightSpace.w;
    projCoords = projCoords * 0.5 + 0.5;

    if (projCoords.z > 1.0 || projCoords.z < 0.0 ||
        projCoords.x < 0.0 || projCoords.x > 1.0 ||
        projCoords.y < 0.0 || projCoords.y > 1.0)
        return 0.0;

    float currentDepth = projCoords.z;
    // Увеличиваем bias на поверхностях, которые почти касательны к лучу.
    // Фиксированный малый bias оставлял self-shadowing в виде полос.
    float bias = max(0.0005, 0.002 * (1.0 - cosTheta));

    float shadow = 0.0;
    vec2 texelSize = 1.0 / textureSize(shadowMap, 0);
    for (int x = -4; x <= 4; ++x) {
        for (int y = -4; y <= 4; ++y) {
            float pcfDepth = texture(shadowMap, projCoords.xy + vec2(x, y) * texelSize).r;
            shadow += (currentDepth - bias > pcfDepth) ? 1.0 : 0.0;
        }
    }
    return shadow / 81.0;
}

uniform samplerCube shadowMapLamp;
uniform float pointShadowFarPlane;

const vec3 pointShadowKernel[20] = vec3[](
    vec3( 1,  1,  1), vec3( 1, -1,  1), vec3(-1, -1,  1), vec3(-1,  1,  1),
    vec3( 1,  1, -1), vec3( 1, -1, -1), vec3(-1, -1, -1), vec3(-1,  1, -1),
    vec3( 1,  1,  0), vec3( 1, -1,  0), vec3(-1, -1,  0), vec3(-1,  1,  0),
    vec3( 1,  0,  1), vec3(-1,  0,  1), vec3( 1,  0, -1), vec3(-1,  0, -1),
    vec3( 0,  1,  1), vec3( 0, -1,  1), vec3( 0, -1, -1), vec3( 0,  1, -1)
);

float CalcPointShadow(vec3 fragPos, vec3 normal, vec3 lightDir) {
    float cosTheta = dot(normal, lightDir);
    if (cosTheta <= 0.0)
        return 1.0;

    vec3 samplePos = fragPos + normal * mix(0.02, 0.005, cosTheta);
    vec3 fragToLight = samplePos - pointLight.position;
    float currentDepth = length(fragToLight);

    if (currentDepth >= pointShadowFarPlane)
        return 0.0;

    // Карта хранит линейную глубину, поэтому bias задаётся в мировых единицах.
    float bias = max(0.01, currentDepth * 0.001);
    float shadow = 0.0;
    float diskRadius = (1.0 + currentDepth / pointShadowFarPlane) / 30.0;
    for (int i = 0; i < 20; ++i) {
        float closestDepth = texture(
            shadowMapLamp, fragToLight + pointShadowKernel[i] * diskRadius
        ).r * pointShadowFarPlane;
        shadow += (currentDepth - bias > closestDepth) ? 1.0 : 0.0;
    }
    return shadow / 20.0;
}


// --- ГЛАВНАЯ ФУНКЦИЯ ---
void main()
{
    vec3 normS = Normal;
    vec3 normG = normalize(cross(dFdx(FragPos), dFdy(FragPos)));
    vec3 viewDir = normalize(viewPos - FragPos);
    normS = faceforward(normS, -viewDir, normS);
    normG = faceforward(normG, -viewDir, normG);


    vec3 totalDiffuse = vec3(0.0);
    vec3 totalSpecular = vec3(0.0);

    // 1. СОЛНЦЕ
    if (useSun) {
        vec3 lightDir = normalize(dirLight.direction);
        float shadow = CalcShadow(dirLight.lightSpaceMatrix, shadowMapSun, normG, lightDir);

        totalDiffuse += (1.0 - shadow) * CalcDiffuse(lightDir, normS, dirLight.color);
        totalSpecular += (1.0 - shadow) * CalcSpecular(lightDir, normS, viewDir, dirLight.color);
    }

    // 2. ЛАМПОЧКА
    if (useLamp) {
        vec3 lightDir = normalize(pointLight.position - FragPos);
        float dist = length(pointLight.position - FragPos);
        float attenuation = CalcAttenuation(dist);
        float shadow = CalcPointShadow(FragPos, normG, lightDir);

        totalDiffuse += (1.0 - shadow) * CalcDiffuse(lightDir, normS, pointLight.color) * attenuation;
        totalSpecular += (1.0 - shadow) * CalcSpecular(lightDir, normS, viewDir, pointLight.color) * attenuation;
    }

    // 3. ПРОЖЕКТОР
    if (useSpotlight) {
        vec3 lightDir = normalize(spotLight.position - FragPos);
        float dist = length(spotLight.position - FragPos);
        float attenuation = CalcAttenuation(dist);

        float theta = dot(lightDir, normalize(-spotLight.direction));
        float epsilon = spotLight.cutOff - spotLight.outerCutOff;
        float intensity = clamp((theta - spotLight.outerCutOff) / epsilon, 0.0, 1.0);

        float shadow = CalcShadow(spotLight.lightSpaceMatrix, shadowMapSpot, normG, lightDir);

        totalDiffuse += (1.0 - shadow) * CalcDiffuse(lightDir, normS, spotLight.color) * attenuation * intensity;
        totalSpecular += (1.0 - shadow) * CalcSpecular(lightDir, normS, viewDir, spotLight.color) * attenuation * intensity;
    }

    // Тень гасит только прямой и отраженный свет, фоновый AmbientLight остаётся всегда
    vec3 result = (vec3(AmbientLight) + totalDiffuse) * Color + totalSpecular;
    FragColor = vec4(result, 1.0f);
}
