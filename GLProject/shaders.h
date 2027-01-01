#pragma once

const char* const VERTEX_SHADER = R"(#version 330 core
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 2) in vec2 uv;
uniform mat4 model;
uniform mat4 viewProjection;
out vec3 worldNormal;
void main()
{
    worldNormal = mat3(transpose(inverse(model))) * normal;
    gl_Position = viewProjection * model * vec4(pos, 1.0);
}
)";

const char* const FRAGMENT_SHADER = R"(#version 330 core
in vec3 worldNormal;
uniform vec3 color;
uniform float alpha;
out vec4 FragColor;
void main()
{
    vec3 toLight = normalize(vec3(0.4, 1.0, 0.6));
    float diffuse = max(dot(normalize(worldNormal), toLight), 0.0);
    FragColor = vec4(color * (0.35 + 0.65 * diffuse), alpha);
}
)";