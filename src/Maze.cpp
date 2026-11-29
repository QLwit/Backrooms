// ============================================================================
// Maze.cpp  见 Maze.h 说明
// ============================================================================

#include "Maze.h"

#include <glm/gtc/matrix_transform.hpp>

#include <random>
#include <stack>
#include <cmath>
#include <algorithm>

namespace
{
    const int DIRX[4] = {  0,  0, -1,  1 };
    const int DIRZ[4] = { -1,  1,  0,  0 };
}

void Maze::Generate(unsigned int seed)
{
    open.assign(cols, std::vector<int>(rows, 0));
    floorH.assign(cols, std::vector<float>(rows, 0.0f));
    lights.clear();
    vertices.clear();

    std::mt19937 rng(seed);

    // 1) 回溯法打通一条必然连通的主通道树
    carveBacktracker(1, 1, rng);

    // 2) 额外拆墙，形成环路与分支（至少一个三叉岔口由后续保证）
    addLoops(rng);

    // 3) 保证存在三叉及以上岔口
    if (JunctionCount() == 0)
    {
        for (int c = 1; c < cols - 1; ++c)
        for (int r = 1; r < rows - 1; ++r)
        {
            if (!open[c][r] || neighborOpen(c, r) != 2) continue;
            for (int d = 0; d < 4; ++d)
            {
                int nc = c + DIRX[d], nr = r + DIRZ[d];
                if (InBounds(nc, nr) && !open[nc][nr])
                {
                    open[nc][nr] = 1;
                    break;
                }
            }
            break;
        }
    }

    // 4) 高度场：平地 + 一条上坡 + 一条下坡
    buildHeightField(rng);

    // 5) 布置荧光灯（点光源）
    placeLights();
}

void Maze::carveBacktracker(int c, int r, std::mt19937& rng)
{
    std::stack<std::pair<int, int>> st;
    open[c][r] = 1;
    st.push({ c, r });

    while (!st.empty())
    {
        auto [cc, rr] = st.top();

        // 收集相距 2 的未访问邻居
        std::vector<int> dirs;
        for (int d = 0; d < 4; ++d)
        {
            int nc = cc + DIRX[d] * 2;
            int nr = rr + DIRZ[d] * 2;
            if (nc > 0 && nc < cols - 1 && nr > 0 && nr < rows - 1 && !open[nc][nr])
                dirs.push_back(d);
        }

        if (dirs.empty()) { st.pop(); continue; }

        int d = dirs[rng() % dirs.size()];
        int nc = cc + DIRX[d] * 2;
        int nr = rr + DIRZ[d] * 2;
        // 打通中间墙
        open[cc + DIRX[d]][rr + DIRZ[d]] = 1;
        open[nc][nr] = 1;
        st.push({ nc, nr });
    }
}

void Maze::addLoops(std::mt19937& rng)
{
    std::uniform_real_distribution<float> prob(0.0f, 1.0f);
    for (int c = 1; c < cols - 1; ++c)
    for (int r = 1; r < rows - 1; ++r)
    {
        if (!open[c][r]) continue;
        // 右侧与下方隔一道墙
        if (c + 2 < cols && open[c + 2][r] && !open[c + 1][r] && prob(rng) < 0.10f)
            open[c + 1][r] = 1;
        if (r + 2 < rows && open[c][r + 2] && !open[c][r + 1] && prob(rng) < 0.10f)
            open[c][r + 1] = 1;
    }
}

void Maze::buildHeightField(std::mt19937& rng)
{
    // 收集所有可通行格
    std::vector<std::pair<int, int>> cells;
    for (int c = 0; c < cols; ++c)
    for (int r = 0; r < rows; ++r)
        if (open[c][r]) cells.push_back({ c, r });

    if (cells.empty()) return;

    auto walk = [&](float step, bool up)
    {
        auto [c, r] = cells[rng() % cells.size()];
        float h = 0.0f;
        int length = 5 + rng() % 3;
        for (int i = 0; i < length; ++i)
        {
            floorH[c][r] = std::clamp(h, -1.2f, 2.0f);
            std::vector<int> dirs;
            for (int d = 0; d < 4; ++d)
            {
                int nc = c + DIRX[d], nr = r + DIRZ[d];
                if (InBounds(nc, nr) && open[nc][nr]) dirs.push_back(d);
            }
            if (dirs.empty()) break;
            int d = dirs[rng() % dirs.size()];
            c += DIRX[d]; r += DIRZ[d];
            h += up ? step : -step;
        }
    };

    walk(0.34f, true);   // 上坡
    walk(0.30f, false);  // 下坡
}

void Maze::placeLights()
{
    std::mt19937 rng(12345);
    std::uniform_real_distribution<float> prob(0.0f, 1.0f);

    for (int c = 0; c < cols; ++c)
    for (int r = 0; r < rows; ++r)
    {
        if (!open[c][r]) continue;
        bool spaced = (c % 2 == 0 && r % 2 == 0);
        if (!spaced && prob(rng) > 0.14f) continue;
        if (lights.size() >= 28) break;

        PointLight L;
        L.position = glm::vec3(CellCenterX(c), floorH[c][r] + ceilHeight - 0.22f, CellCenterZ(r));
        // 暖黄色荧光灯，略带频闪由主程序按时间微调强度
        L.color     = glm::vec3(1.0f, 0.93f, 0.78f);
        L.intensity = 1.35f;
        L.range     = 9.0f;
        lights.push_back(L);
    }
    // 兜底：保证至少 2 盏
    if (lights.size() < 2)
    {
        for (int c = 1; c < cols && lights.size() < 2; c += 2)
        for (int r = 1; r < rows && lights.size() < 2; r += 2)
        {
            if (!open[c][r]) continue;
            PointLight L;
            L.position = glm::vec3(CellCenterX(c), floorH[c][r] + ceilHeight - 0.22f, CellCenterZ(r));
            L.color = glm::vec3(1.0f, 0.93f, 0.78f);
            L.intensity = 1.35f; L.range = 9.0f;
            lights.push_back(L);
        }
    }
}

// --------------------------------------------------------------------------
// 几何构建
// --------------------------------------------------------------------------

void Maze::BuildMesh()
{
    vertices.clear();
    const float half = cellSize * 0.5f;

    for (int c = 0; c < cols; ++c)
    for (int r = 0; r < rows; ++r)
    {
        if (!open[c][r]) continue;

        float cx = CellCenterX(c);
        float cz = CellCenterZ(r);
        float f  = floorH[c][r];
        float top = f + ceilHeight;

        float x0 = cx - half, x1 = cx + half;
        float z0 = cz - half, z1 = cz + half;

        // 地面（地毯）material 0
        addQuad({ x0, f, z0 }, { x1, f, z0 }, { x1, f, z1 }, { x0, f, z1 },
                { 0, 1, 0 }, 0, { cellSize, cellSize });
        // 吊顶 material 2
        addQuad({ x0, top, z1 }, { x1, top, z1 }, { x1, top, z0 }, { x0, top, z0 },
                { 0, -1, 0 }, 2, { cellSize, cellSize });

        // 四周墙体（邻格不可通行或越界）
        auto wall = [&](int d)
        {
            int nc = c + DIRX[d], nr = r + DIRZ[d];
            if (InBounds(nc, nr) && open[nc][nr]) return;
            float nb = InBounds(nc, nr) ? floorH[nc][nr] : f;
            float bottom = std::min(f, nb);
            float wt = top;

            if (d == 0) // 北 -Z
                addQuad({ x0, bottom, z0 }, { x1, bottom, z0 }, { x1, wt, z0 }, { x0, wt, z0 },
                        { 0, 0, -1 }, 1, { cellSize, ceilHeight });
            else if (d == 1) // 南 +Z
                addQuad({ x1, bottom, z1 }, { x0, bottom, z1 }, { x0, wt, z1 }, { x1, wt, z1 },
                        { 0, 0, 1 }, 1, { cellSize, ceilHeight });
            else if (d == 2) // 西 -X
                addQuad({ x0, bottom, z1 }, { x0, bottom, z0 }, { x0, wt, z0 }, { x0, wt, z1 },
                        { -1, 0, 0 }, 1, { cellSize, ceilHeight });
            else // 东 +X
                addQuad({ x1, bottom, z0 }, { x1, bottom, z1 }, { x1, wt, z1 }, { x1, wt, z0 },
                        { 1, 0, 0 }, 1, { cellSize, ceilHeight });
        };
        wall(0); wall(1); wall(2); wall(3);
    }

    // 荧光灯自发光面板（与点光源位置一一对应，贴在吊顶下方）
    for (const auto& L : lights)
    {
        float px = L.position.x, pz = L.position.z;
        float py = L.position.y + 0.06f;
        float w = 0.7f, d = 0.18f;
        addQuad({ px - w, py, pz - d }, { px + w, py, pz - d },
                { px + w, py, pz + d }, { px - w, py, pz + d },
                { 0, -1, 0 }, 3, { 1.4f, 0.36f });
    }

    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, vertices.size() * sizeof(float), vertices.data(), GL_STATIC_DRAW);

    const GLsizei stride = 9 * sizeof(float);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, stride, (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, stride, (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, stride, (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(3, 1, GL_FLOAT, GL_FALSE, stride, (void*)(8 * sizeof(float)));
    glBindVertexArray(0);
}

void Maze::Draw() const
{
    glBindVertexArray(vao);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(vertices.size() / 9));
    glBindVertexArray(0);
}

void Maze::pushVertex(const glm::vec3& p, const glm::vec3& n,
                      const glm::vec2& uv, float material)
{
    vertices.push_back(p.x); vertices.push_back(p.y); vertices.push_back(p.z);
    vertices.push_back(n.x); vertices.push_back(n.y); vertices.push_back(n.z);
    vertices.push_back(uv.x); vertices.push_back(uv.y);
    vertices.push_back(material);
}

void Maze::addQuad(const glm::vec3& p0, const glm::vec3& p1, const glm::vec3& p2,
                   const glm::vec3& p3, const glm::vec3& n, float material,
                   const glm::vec2& uvScale)
{
    // 两个三角形：0-1-2, 0-2-3
    glm::vec2 uv0(0.0f, 0.0f);
    glm::vec2 uv1(uvScale.x, 0.0f);
    glm::vec2 uv2(uvScale.x, uvScale.y);
    glm::vec2 uv3(0.0f, uvScale.y);
    pushVertex(p0, n, uv0, material);
    pushVertex(p1, n, uv1, material);
    pushVertex(p2, n, uv2, material);
    pushVertex(p0, n, uv0, material);
    pushVertex(p2, n, uv2, material);
    pushVertex(p3, n, uv3, material);
}

// --------------------------------------------------------------------------
// 查询
// --------------------------------------------------------------------------

bool Maze::IsFree(float x, float z) const
{
    float gx = x / cellSize + cols * 0.5f;
    float gz = z / cellSize + rows * 0.5f;
    int c = (int)std::floor(gx);
    int r = (int)std::floor(gz);
    if (!InBounds(c, r)) return false;
    return open[c][r] == 1;
}

float Maze::FloorHeight(float x, float z) const
{
    float gx = x / cellSize + cols * 0.5f;
    float gz = z / cellSize + rows * 0.5f;
    gx = std::clamp(gx, 0.0f, cols - 1.001f);
    gz = std::clamp(gz, 0.0f, rows - 1.001f);
    int c0 = (int)std::floor(gx), r0 = (int)std::floor(gz);
    int c1 = std::min(c0 + 1, cols - 1), r1 = std::min(r0 + 1, rows - 1);
    float fx = gx - c0, fz = gz - r0;
    float h00 = floorH[c0][r0], h10 = floorH[c1][r0];
    float h01 = floorH[c0][r1], h11 = floorH[c1][r1];
    float hx0 = h00 * (1 - fx) + h10 * fx;
    float hx1 = h01 * (1 - fx) + h11 * fx;
    return hx0 * (1 - fz) + hx1 * fz;
}

glm::vec3 Maze::StartPosition() const
{
    float x = CellCenterX(1);
    float z = CellCenterZ(1);
    return glm::vec3(x, floorH[1][1] + 1.65f, z);
}

int Maze::neighborOpen(int c, int r) const
{
    int n = 0;
    for (int d = 0; d < 4; ++d)
    {
        int nc = c + DIRX[d], nr = r + DIRZ[d];
        if (InBounds(nc, nr) && open[nc][nr]) ++n;
    }
    return n;
}

int Maze::JunctionCount() const
{
    int n = 0;
    for (int c = 0; c < cols; ++c)
    for (int r = 0; r < rows; ++r)
        if (open[c][r] && neighborOpen(c, r) >= 3) ++n;
    return n;
}

int Maze::OpenCellCount() const
{
    int n = 0;
    for (int c = 0; c < cols; ++c)
    for (int r = 0; r < rows; ++r)
        if (open[c][r]) ++n;
    return n;
}

int Maze::CorridorCount() const
{
    int runs = 0;
    // 水平贯通段
    for (int r = 0; r < rows; ++r)
    {
        int len = 0;
        for (int c = 0; c <= cols; ++c)
        {
            if (c < cols && open[c][r]) { ++len; }
            else { if (len >= 2) ++runs; len = 0; }
        }
    }
    // 竖直贯通段
    for (int c = 0; c < cols; ++c)
    {
        int len = 0;
        for (int r = 0; r <= rows; ++r)
        {
            if (r < rows && open[c][r]) { ++len; }
            else { if (len >= 2) ++runs; len = 0; }
        }
    }
    return runs;
}
