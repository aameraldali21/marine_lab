#pragma once

const char *const VERTEX_SHADER = R"(#version 330 core
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;

uniform mat4 model;
uniform mat4 viewProjection;

out vec3 worldNormal;
out vec3 worldPosition;
out vec2 texCoord;

void main()
{
    vec4 worldPos = model * vec4(pos, 1.0);
    worldPosition = worldPos.xyz;
    worldNormal = mat3(transpose(inverse(model))) * normal;
    texCoord = uv;
    gl_Position = viewProjection * worldPos;
}
)";

const char *const FRAGMENT_SHADER = R"(#version 330 core
in vec3 worldNormal;
in vec3 worldPosition;
in vec2 texCoord;

uniform vec3 color;
uniform float alpha;
uniform bool useTexture;
uniform sampler2D diffuseTexture;
uniform bool useFog;
uniform vec3 fogColor;
uniform vec3 cameraPosition;
uniform float fogDensity;
uniform vec3 lightPositions[3]; //todo
uniform vec3 lightColors[3]; //todo
uniform float lightStrength; //todo

out vec4 FragColor;

void main()
{
    vec3 baseColor = color;
    float outputAlpha = alpha;
    if (useTexture)
    {
        vec4 texel = texture(diffuseTexture, texCoord);
        baseColor *= texel.rgb;
        outputAlpha *= texel.a;
    }

    //todo

    vec3 N = normalize(worldNormal);

// Directional light
vec3 toLight = normalize(vec3(0.4, 1.0, 0.6));
float diffuse = max(dot(N, toLight), 0.0);
vec3 litColor = baseColor * (0.25 + 0.45 * diffuse);

// Aquarium point lights
vec3 pointLighting = vec3(0.0);

for (int i = 0; i < 3; i++)
{
    vec3 lightVector = lightPositions[i] - worldPosition;
    float distanceToLight = length(lightVector);
    vec3 lightDir = normalize(lightVector);

    float pointDiffuse = max(dot(N, lightDir), 0.0);

    float attenuation = 1.0 /
        (1.0 + 0.14 * distanceToLight
         + 0.07 * distanceToLight * distanceToLight);

    pointLighting += lightColors[i] * pointDiffuse * attenuation;
}

litColor += baseColor * pointLighting * lightStrength; 

    //todo
    
    if (useFog)
    {
        float distanceToCamera = length(cameraPosition - worldPosition);
        float fogFactor = exp(-max(fogDensity, 0.0) * distanceToCamera);
        litColor = mix(fogColor, litColor, clamp(fogFactor, 0.0, 1.0));
    }
    FragColor = vec4(litColor, outputAlpha);
}
)";