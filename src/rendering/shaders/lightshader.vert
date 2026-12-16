#version 330 core

layout (location = 0) in vec3 VertexPos;
layout (location = 1) in vec3 VertexColor;
layout (location = 2) in vec3 VertexNormal;

out vec3 Color;
out vec3 FragPos;
out vec3 Normal;

uniform mat4 MVP;
uniform mat4 model;

void main()
{
	gl_Position = MVP * vec4(VertexPos, 1.0);
	FragPos = vec3(model * vec4(VertexPos, 1.0));
	Normal = mat3(transpose(inverse(model))) * VertexNormal;
	Color = VertexColor;
}
