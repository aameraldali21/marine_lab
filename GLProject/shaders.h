#pragma once

const char* VERTEX_SHADER = R"(#version 330 core
layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 vertexColor;
uniform mat4 mvp;
uniform vec3 tint;
out vec3 color;
void main()
{
    gl_Position = mvp * vec4(pos, 1.0);
    color = vertexColor * tint;
}
)";

const char* FRAGMENT_SHADER = R"(#version 330 core
in vec3 color;
out vec4 FragColor;
void main()
{
    FragColor = vec4(color, 1.0);
}
)";