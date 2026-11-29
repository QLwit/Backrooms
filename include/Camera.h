#pragma once

// ============================================================================
// Camera.h
// 第一人称相机：偏航(yaw)/俯仰(pitch)控制朝向，提供观察矩阵与前进/右移方向。
// 位置与碰撞由主程序结合迷宫约束更新，相机本身只维护视角与基础方向向量。
// ============================================================================

#include <glad/gl.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

class Camera
{
public:
    glm::vec3 Position;
    float Yaw   = -90.0f;   // 初始朝向 -Z
    float Pitch =   0.0f;

    float MovementSpeed = 4.0f;
    float MouseSensitivity = 0.12f;
    float Zoom = 60.0f;

    Camera(glm::vec3 pos = glm::vec3(0.0f))
        : Position(pos) {}

    // 由鼠标偏移更新偏航/俯仰，限制俯仰角避免翻转。
    void ProcessMouse(float dx, float dy)
    {
        dx *= MouseSensitivity;
        dy *= MouseSensitivity;

        Yaw   += dx;
        Pitch += dy;
        if (Pitch >  89.0f) Pitch =  89.0f;
        if (Pitch < -89.0f) Pitch = -89.0f;
        updateVectors();
    }

    glm::mat4 GetViewMatrix() const
    {
        return glm::lookAt(Position, Position + Front, Up);
    }

    glm::vec3 FrontDir() const  { return Front; }
    glm::vec3 RightDir() const  { return Right; }
    glm::vec3 UpDir() const     { return Up; }

private:
    glm::vec3 Front = glm::vec3(0.0f, 0.0f, -1.0f);
    glm::vec3 Right = glm::vec3(1.0f, 0.0f,  0.0f);
    glm::vec3 Up    = glm::vec3(0.0f, 1.0f,  0.0f);

    void updateVectors()
    {
        glm::vec3 front;
        front.x = cosf(glm::radians(Yaw)) * cosf(glm::radians(Pitch));
        front.y = sinf(glm::radians(Pitch));
        front.z = sinf(glm::radians(Yaw)) * cosf(glm::radians(Pitch));
        Front = glm::normalize(front);
        Right = glm::normalize(glm::cross(Front, glm::vec3(0.0f, 1.0f, 0.0f)));
        Up    = glm::normalize(glm::cross(Right, Front));
    }
};
