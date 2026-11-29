// overlay.vert —— 俯视小地图 / 屏幕叠加层顶点着色器
#version 330 core

layout (location = 0) in vec2 aPos;    // 直接为 NDC 坐标
layout (location = 1) in vec3 aColor;

out vec3 vColor;

void main()
{
    vColor = aColor;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
