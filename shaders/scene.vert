// scene.vert —— 场景顶点着色器（独立文件，运行时由 Shader.h 读取编译）
#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aTexCoord;
layout (location = 3) in float aMaterial;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;

out vec3  WorldPos;
out vec3  Normal;
out vec2  TexCoord;
out float Material;

void main()
{
    vec4 world = uModel * vec4(aPos, 1.0);
    WorldPos  = world.xyz;
    Normal    = mat3(transpose(inverse(uModel))) * aNormal;
    TexCoord  = aTexCoord;
    Material  = aMaterial;
    gl_Position = uProjection * uView * world;
}
