#pragma once

// ============================================================================
// Maze.h
// 随机后室迷宫：网格上用回溯法打通连通通道，再额外拆墙形成分支与环路；
// 高度场区分平地 / 上坡 / 下坡；生成天花板荧光灯对应的点光源；
// 提供自由空间判定、地面高度采样与第一人称出生点。
// 所有几何均由代码在运行时生成，不读取任何外部模型/贴图。
// ============================================================================

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <vector>
#include <string>
#include <random>

struct PointLight
{
    glm::vec3 position;
    glm::vec3 color;
    float     intensity;
    float     range;
};

class Maze
{
public:
    int  cols = 23;          // 网格列数（奇数）
    int  rows = 23;          // 网格行数（奇数）
    float cellSize = 3.2f;   // 每格世界尺寸（米）
    float ceilHeight = 3.0f; // 吊顶高度

    std::vector<std::vector<int>>   open;     // 1 可通行 / 0 墙体
    std::vector<std::vector<float>> floorH;   // 每格地面高度（上坡/下坡/平地）
    std::vector<PointLight> lights;

    // 生成一次随机布局。seed 为随机种子，每次启动可取系统时间。
    void Generate(unsigned int seed);

    // 由迷宫数据构建一次性网格（VAO/VBO）。顶点布局：
    // pos(3) normal(3) uv(2) material(1)，共 9 float/顶点。
    void BuildMesh();
    void Draw() const;

    // ---- 碰撞与地形查询 ---------------------------------------------------
    bool  IsFree(float x, float z) const;          // 某世界坐标是否可通行
    float FloorHeight(float x, float z) const;      // 双线性采样地面高度
    glm::vec3 StartPosition() const;                // 出生点（世界坐标，含眼高）

    // 统计信息（用于文档/调试）
    int CorridorCount() const;   // 水平+竖直最长贯通段数量
    int JunctionCount() const;  // 三叉及以上岔口数量
    int OpenCellCount() const;

    // 世界坐标 <-> 网格（格子中心 world(c)，与 IsFree 反解严格互逆）
    float CellCenterX(int c) const { return (c - (cols - 1) * 0.5f) * cellSize; }
    float CellCenterZ(int r) const { return (r - (rows - 1) * 0.5f) * cellSize; }
    bool  InBounds(int c, int r) const { return c >= 0 && c < cols && r >= 0 && r < rows; }

private:
    GLuint vao = 0, vbo = 0;
    std::vector<float> vertices;

    void  carveBacktracker(int c, int r, std::mt19937& rng);
    void  addLoops(std::mt19937& rng);
    void  buildHeightField(std::mt19937& rng);
    void  placeLights();
    int   neighborOpen(int c, int r) const;

    void  pushVertex(const glm::vec3& p, const glm::vec3& n,
                     const glm::vec2& uv, float material);
    void  addQuad(const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2,
                  const glm::vec3& p3, const glm::vec3& n, float material,
                  const glm::vec2& uvScale);
};
