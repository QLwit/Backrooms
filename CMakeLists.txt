# 可选跨平台构建脚本（主交付为 Visual Studio 工程 Backrooms.sln）
cmake_minimum_required(VERSION 3.16)
project(Backrooms CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(OpenGL REQUIRED)

# GLFW：优先使用已安装 / vcpkg 集成的 glfw3
find_package(glfw3 QUIET)

add_executable(Backrooms
    src/main.cpp
    src/Maze.cpp
    thirdparty/glad/src/gl.c
)

target_include_directories(Backrooms PRIVATE
    include
    thirdparty/glad/include
    thirdparty/glfw/include
    thirdparty/glm
)

if(glfw3_FOUND)
    target_link_libraries(Backrooms PRIVATE glfw OpenGL::GL)
else()
    # 若未找到 glfw3，请先通过 vcpkg 安装：vcpkg install glfw3
    message(WARNING "glfw3 not found. Install it via vcpkg (glfw3) or system package.")
    target_link_libraries(Backrooms PRIVATE OpenGL::GL)
endif()

if(UNIX AND NOT APPLE)
    target_link_libraries(Backrooms PRIVATE X11 pthread dl)
endif()

# 将着色器目录留在源码树；运行时工作目录请设为本工程根目录
