#pragma once

static const char* VERTEX_SHADER_SRC = R"(
#version 330 core
#define VERT_POSITION 0
#define VERT_TEXCOORD 1
#define VERT_NORMAL   2

layout(location = VERT_POSITION) in vec3 position;
layout(location = VERT_TEXCOORD) in vec2 texcoord;
layout(location = VERT_NORMAL)   in vec3 normal;

uniform struct Transform {
    mat4 model;
    mat4 viewProjection;
    mat3 normal;
    vec3 viewPosition;
} transform;

uniform struct DirectionalLight {
    vec4 position;
    vec4 ambient;
    vec4 diffuse;
    vec4 specular;
} light;

uniform int   uEffect;
uniform float uTime;
uniform float uObjHeight;

out Vertex {
    vec2 texcoord;
    vec3 normal;
    vec3 lightDir;
    vec3 viewDir;
    vec3 worldPos;
} Vert;

void main(void) {
    vec3 local = position;
    vec4 vertex = transform.model * vec4(position, 1.0);
    vec3 n = transform.normal * normal;

    if (uEffect == 1) {
        float hNorm = clamp(local.y / max(uObjHeight, 1e-4), 0.0, 1.0);
        float amp = smoothstep(0.0, 0.35, hNorm);
        float swayX = sin(uTime * 2.2) * 0.025;
        vertex.x += swayX * amp;
    }

    if (uEffect == 2) {
        float angZ = sin(uTime * 1.5) * 0.10;
        float angX = sin(uTime * 1.1 + 0.7) * 0.04;

        float cz = cos(angZ), sz = sin(angZ);
        float cx = cos(angX), sx = sin(angX);

        vec3 center = (transform.model * vec4(0.0, 0.0, 0.0, 1.0)).xyz;
        vec3 d = vertex.xyz - center;

        vec3 d1 = vec3(d.x,
                       cx * d.y - sx * d.z,
                       sx * d.y + cx * d.z);
        vec3 d2 = vec3(cz * d1.x - sz * d1.y,
                       sz * d1.x + cz * d1.y,
                       d1.z);
        vertex.xyz = center + d2;

        n = vec3(n.x,
                 cx * n.y - sx * n.z,
                 sx * n.y + cx * n.z);
        n = vec3(cz * n.x - sz * n.y,
                 sz * n.x + cz * n.y,
                 n.z);
    }

    Vert.viewDir  = transform.viewPosition - vertex.xyz;
    Vert.normal   = n;
    Vert.lightDir = vec3(light.position);
    Vert.worldPos = vertex.xyz;

    gl_Position = transform.viewProjection * vertex;
    Vert.texcoord = texcoord;
}
)";

static const char* FRAGMENT_SHADER_SRC = R"(
#version 330 core
#define FRAG_OUTPUT0 0
layout(location = FRAG_OUTPUT0) out vec4 color;

uniform struct DirectionalLight {
    vec4 position;
    vec4 ambient;
    vec4 diffuse;
    vec4 specular;
} light;

uniform struct Material {
    sampler2D texture;
    vec4 ambient;
    vec4 diffuse;
    vec4 specular;
    vec4 emission;
    float shininess;
} material;

uniform struct PointLight {
    vec4 position;
    vec4 ambient;
    vec4 diffuse;
    vec4 specular;
    vec3 attenuation;
} pointLights[8];

uniform int   uPointLightCount;
uniform int   uTargetMode;
uniform float uTime;
uniform vec3  uTargetCenter;
uniform float uTargetRadius;

uniform sampler2D uLightmap;

in Vertex {
    vec2 texcoord;
    vec3 normal;
    vec3 lightDir;
    vec3 viewDir;
    vec3 worldPos;
} Vert;

void main(void) {
    vec3 N = normalize(Vert.normal);
    vec3 V = normalize(Vert.viewDir);

    if (dot(N, V) < 0.0) N = -N;

    vec3 texRGB = texture(material.texture, Vert.texcoord).rgb;

    // --- Направленный свет ---
    vec3 Ldir = normalize(Vert.lightDir);
    vec3 base = material.emission.rgb * texRGB
              + material.ambient.rgb  * light.ambient.rgb  * texRGB
              + material.diffuse.rgb  * light.diffuse.rgb  * max(dot(N, Ldir), 0.0) * texRGB
              + material.specular.rgb * light.specular.rgb
                * pow(max(dot(reflect(-Ldir, N), V), 0.0), material.shininess);

    // --- Точечные фонари ---
    for (int i = 0; i < uPointLightCount; ++i) {
        vec3  toLight = pointLights[i].position.xyz - Vert.worldPos;
        float dist    = length(toLight);
        vec3  L       = normalize(toLight);
        float att     = 1.0 / (pointLights[i].attenuation.x
                             + pointLights[i].attenuation.y * dist
                             + pointLights[i].attenuation.z * dist * dist);

        vec3 pl = pointLights[i].ambient.rgb
                + pointLights[i].diffuse.rgb  * max(dot(N, L), 0.0)
                + pointLights[i].specular.rgb
                  * pow(max(dot(reflect(-L, N), V), 0.0), material.shininess);

        base += material.diffuse.rgb * pl * att * texRGB;
    }

    color = vec4(base, 1.0);

    // --- Lightmap (запечённое освещение) ---
    vec3 lm = texture(uLightmap, Vert.texcoord).rgb;
    color.rgb *= lm;

    // --- Мишень (obj4): кольца, сходящиеся к центру ---
    if (uTargetMode == 1) {
        vec3 d = Vert.worldPos - uTargetCenter;
        float r = length(d);

        float ring = fract(r / max(uTargetRadius, 1e-4) * 6.0 + uTime * 1.5);
        float isRed = step(0.5, ring);

        vec3 redCol    = vec3(0.85, 0.10, 0.10);
        vec3 whiteCol  = vec3(0.95, 0.95, 0.95);
        vec3 targetCol = mix(whiteCol, redCol, isRed);

        color.rgb = mix(color.rgb, targetCol * texRGB, 0.9);
    }

    color.rgb *= 1.3;
}
)";