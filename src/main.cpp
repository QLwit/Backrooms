// ============================================================================
// main.cpp —— 第一人称低恐后室（C++ / OpenGL 3.3 / GLAD / GLFW / GLM）
// 约束：无游戏引擎、无外部模型/贴图/音频；几何与纹理全部运行时代码生成；
// 着色器为独立 .vert/.frag 文件，运行时从磁盘读取编译。
// ============================================================================

#include <glad/gl.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

#include "Shader.h"
#include "Camera.h"
#include "Maze.h"

#include <vector>
#include <string>
#include <iostream>
#include <cstdio>
#include <ctime>
#include <cmath>
#include <sstream>

// ---- 全局状态（供回调访问）------------------------------------------------
static Camera*   g_camera = nullptr;
static Maze*     g_maze   = nullptr;
static int        g_width  = 1280;
static int        g_height = 720;
static bool       g_firstMouse = true;
static float      g_lastX = 0.0f, g_lastY = 0.0f;
static double     g_lastFrame = 0.0;

const float EYE_HEIGHT  = 1.65f;
const float PLAYER_RADIUS = 0.32f;
const int   MAX_LIGHTS   = 32;

// --------------------------------------------------------------------------
void framebufferSizeCallback(GLFWwindow*, int w, int h)
{
    g_width = w; g_height = h;
    glViewport(0, 0, w, h);
}

void mouseCallback(GLFWwindow*, double xpos, double ypos)
{
    if (g_firstMouse) { g_lastX = (float)xpos; g_lastY = (float)ypos; g_firstMouse = false; }
    float dx = (float)xpos - g_lastX;
    float dy = g_lastY - (float)ypos;
    g_lastX = (float)xpos; g_lastY = (float)ypos;
    if (g_camera) g_camera->ProcessMouse(dx, dy);
}

// 圆形半径内是否均可通行（四点采样）
bool freeCircle(const Maze& m, float x, float z)
{
    if (!m.IsFree(x, z)) return false;
    const float r = PLAYER_RADIUS;
    if (!m.IsFree(x + r, z)) return false;
    if (!m.IsFree(x - r, z)) return false;
    if (!m.IsFree(x, z + r)) return false;
    if (!m.IsFree(x, z - r)) return false;
    return true;
}

// 轴向分离移动：先 X 后 Z，各自做碰撞回退
void movePlayer(Camera& cam, const Maze& m, float dx, float dz)
{
    glm::vec3 p = cam.Position;
    if (freeCircle(m, p.x + dx, p.z)) p.x += dx;
    if (freeCircle(m, p.x, p.z + dz)) p.z += dz;
    cam.Position = p;
    // 贴合地面高度（上坡/下坡/平地）
    cam.Position.y = m.FloorHeight(p.x, p.z) + EYE_HEIGHT;
}

// --------------------------------------------------------------------------
// 小地图叠加层
struct OvVertex { float x, y, r, g, b; };

static void addQuad(std::vector<OvVertex>& v,
                    float x0, float y0, float x1, float y1,
                    glm::vec3 c)
{
    OvVertex q[6] = {
        { x0, y0, c.r, c.g, c.b }, { x1, y0, c.r, c.g, c.b }, { x1, y1, c.r, c.g, c.b },
        { x0, y0, c.r, c.g, c.b }, { x1, y1, c.r, c.g, c.b }, { x0, y1, c.r, c.g, c.b },
    };
    for (int i = 0; i < 6; ++i) v.push_back(q[i]);
}

int main()
{
    // ---- GLFW 初始化 -----------------------------------------------------
    if (!glfwInit()) { std::cerr << "glfwInit failed\n"; return -1; }
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(g_width, g_height, "Backrooms", nullptr, nullptr);
    if (!window) { std::cerr << "window creation failed\n"; glfwTerminate(); return -1; }
    glfwMakeContextCurrent(window);

    if (!gladLoadGL(glfwGetProcAddress)) { std::cerr << "glad load failed\n"; return -1; }

    glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
    glfwSetCursorPosCallback(window, mouseCallback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    // ---- 随机生成迷宫（每次启动布局不同）--------------------------------
    Maze maze;
    g_maze = &maze;
    unsigned int seed = (unsigned int)std::time(nullptr);
    maze.Generate(seed);
    maze.BuildMesh();

    Camera camera(maze.StartPosition());
    g_camera = &camera;

    // ---- 着色器（独立文件，磁盘读取编译）--------------------------------
    Shader sceneShader, overlayShader;
    if (!sceneShader.Load("shaders/scene.vert", "shaders/scene.frag")) return -1;
    if (!overlayShader.Load("shaders/overlay.vert", "shaders/overlay.frag")) return -1;

    // ---- 场景状态 ---------------------------------------------------------
    glEnable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    glClearColor(0.30f, 0.28f, 0.22f, 1.0f);

    // 叠加层 VAO/VBO（小地图）
    GLuint ovVao, ovVbo;
    glGenVertexArrays(1, &ovVao);
    glGenBuffers(1, &ovVbo);
    glBindVertexArray(ovVao);
    glBindBuffer(GL_ARRAY_BUFFER, ovVbo);
    glBufferData(GL_ARRAY_BUFFER, 1, nullptr, GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(2 * sizeof(float)));
    glBindVertexArray(0);

    // 雾参数
    glm::vec3 fogColor  = glm::vec3(0.36f, 0.34f, 0.27f);
    float     fogDensity = 0.055f;

    // FPS / 标题栏刷新计时
    int   frameCount = 0;
    double fpsTimer  = 0.0;
    int   fps        = 0;

    // ---- 主循环 -----------------------------------------------------------
    while (!glfwWindowShouldClose(window))
    {
        double now = glfwGetTime();
        float dt = (float)(now - g_lastFrame);
        g_lastFrame = now;

        // --- 输入移动 ---
        float speed = camera.MovementSpeed;
        if (glfwGetKey(window, GLFW_KEY_LEFT_SHIFT) == GLFW_PRESS) speed *= 1.7f;

        glm::vec3 front = camera.FrontDir(); front.y = 0.0f;
        front = glm::normalize(front);
        glm::vec3 right = camera.RightDir(); right.y = 0.0f; right = glm::normalize(right);

        glm::vec3 wish(0.0f);
        if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS) wish += front;
        if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS) wish -= front;
        if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS) wish += right;
        if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS) wish -= right;
        if (glm::length(wish) > 0.001f) wish = glm::normalize(wish);

        // 极轻微行走起伏（低恐氛围，非强闪）
        static float bob = 0.0f;
        bob += dt * (glm::length(wish) > 0.001f ? 6.0f : 0.0f);
        float bobY = std::sin(bob) * 0.025f;

        movePlayer(camera, maze, wish.x * speed * dt, wish.z * speed * dt);
        camera.Position.y += bobY;

        // --- 渲染场景 ---
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        sceneShader.Use();
        glm::mat4 view = camera.GetViewMatrix();
        glm::mat4 proj = glm::perspective(glm::radians(camera.Zoom),
                                          (float)g_width / (float)g_height, 0.1f, 120.0f);
        sceneShader.SetMat4("uModel", glm::mat4(1.0f));
        sceneShader.SetMat4("uView", view);
        sceneShader.SetMat4("uProjection", proj);
        sceneShader.SetVec3("uViewPos", camera.Position);
        sceneShader.SetVec3("uFogColor", fogColor);
        sceneShader.SetFloat("uFogDensity", fogDensity);
        sceneShader.SetFloat("uTime", (float)now);

        // 上传点光源（与荧光灯位置对应，按距离衰减）
        int n = std::min((int)maze.lights.size(), MAX_LIGHTS);
        sceneShader.SetInt("uLightCount", n);
        for (int i = 0; i < n; ++i)
        {
            std::string idx = "uLights[" + std::to_string(i) + "].";
            sceneShader.SetVec3(idx + "position", maze.lights[i].position);
            sceneShader.SetVec3(idx + "color", maze.lights[i].color);
            sceneShader.SetFloat(idx + "intensity", maze.lights[i].intensity);
            sceneShader.SetFloat(idx + "range", maze.lights[i].range);
        }
        maze.Draw();

        // --- 俯视小地图（右上角叠加）---
        std::vector<OvVertex> ov;
        const float mapSize = 0.34f;                 // NDC 边长
        const float mapX0 = 1.0f - mapSize - 0.03f;
        const float mapY0 = 1.0f - mapSize - 0.03f;
        const float mapX1 = 1.0f - 0.03f;
        const float mapY1 = 1.0f - 0.03f;

        float worldW = maze.cols * maze.cellSize;
        float worldH = maze.rows * maze.cellSize;
        auto toNdcX = [&](float wx) { return mapX0 + (wx / worldW + 0.5f) * mapSize; };
        auto toNdcZ = [&](float wz) { return mapY1 - (wz / worldH + 0.5f) * mapSize; };

        // 地图底框
        addQuad(ov, mapX0, mapY0, mapX1, mapY1, glm::vec3(0.08f, 0.07f, 0.05f));

        glm::vec3 cellCol(0.55f, 0.47f, 0.28f);
        float half = maze.cellSize * 0.5f;
        for (int c = 0; c < maze.cols; ++c)
        for (int r = 0; r < maze.rows; ++r)
        {
            if (!maze.open[c][r]) continue;
            float cx = maze.CellCenterX(c), cz = maze.CellCenterZ(r);
            addQuad(ov, toNdcX(cx - half), toNdcZ(cz + half),
                        toNdcX(cx + half), toNdcZ(cz - half), cellCol);
        }
        // 灯光点位
        for (const auto& L : maze.lights)
        {
            float px = toNdcX(L.position.x), py = toNdcZ(L.position.z);
            addQuad(ov, px - 0.006f, py - 0.006f, px + 0.006f, py + 0.006f,
                    glm::vec3(1.0f, 0.9f, 0.6f));
        }
        // 玩家朝向三角
        {
            float px = toNdcX(camera.Position.x);
            float py = toNdcZ(camera.Position.z);
            glm::vec3 f = camera.FrontDir();
            float dx = f.x, dy = -f.z;
            float len = std::sqrt(dx * dx + dy * dy);
            if (len > 0.001f) { dx /= len; dy /= len; }
            float s = 0.018f;
            glm::vec3 tip  (px + dx * s, py + dy * s, 0.0f);
            glm::vec3 base (px - dx * s * 0.6f, py - dy * s * 0.6f, 0.0f);
            glm::vec3 perp (-dy, dx, 0.0f);
            glm::vec3 b1 = base + perp * s * 0.5f;
            glm::vec3 b2 = base - perp * s * 0.5f;
            glm::vec3 pc(0.95f, 0.25f, 0.2f);
            OvVertex tri[6] = {
                { tip.x, tip.y, pc.r, pc.g, pc.b }, { b1.x, b1.y, pc.r, pc.g, pc.b }, { b2.x, b2.y, pc.r, pc.g, pc.b },
                { tip.x, tip.y, pc.r, pc.g, pc.b }, { b2.x, b2.y, pc.r, pc.g, pc.b }, { b1.x, b1.y, pc.r, pc.g, pc.b },
            };
            for (int i = 0; i < 6; ++i) ov.push_back(tri[i]);
        }

        glDisable(GL_DEPTH_TEST);
        overlayShader.Use();
        glBindVertexArray(ovVao);
        glBindBuffer(GL_ARRAY_BUFFER, ovVbo);
        glBufferData(GL_ARRAY_BUFFER, ov.size() * sizeof(OvVertex), ov.data(), GL_DYNAMIC_DRAW);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)ov.size());
        glBindVertexArray(0);
        glEnable(GL_DEPTH_TEST);

        // --- 标题栏周期刷新：FPS + 相机坐标 ---
        frameCount++;
        fpsTimer += dt;
        if (fpsTimer >= 0.5)
        {
            fps = (int)(frameCount / fpsTimer);
            frameCount = 0; fpsTimer = 0.0;
            char title[160];
            std::snprintf(title, sizeof(title),
                "Backrooms  |  FPS: %d  |  X: %.2f  Y: %.2f  Z: %.2f  |  走廊:%d 岔口:%d",
                fps, camera.Position.x, camera.Position.y, camera.Position.z,
                maze.CorridorCount(), maze.JunctionCount());
            glfwSetWindowTitle(window, title);
        }

        glfwSwapBuffers(window);
        glfwPollEvents();

        if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
            glfwSetWindowShouldClose(window, GLFW_TRUE);
    }

    glfwTerminate();
    return 0;
}
