#pragma once

// ============================================================================
// Shader.h
// 负责在程序运行时从磁盘读取独立的 .vert / .frag 着色器文件，编译并链接为
// 一个着色器程序。符合上机约束：GLSL 不允许以字符串常量内联在 .cpp 中。
// ============================================================================

#include <glad/gl.h>
#include <glm/glm.hpp>

#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <unordered_map>

class Shader
{
public:
    Shader() = default;

    // 从磁盘加载并编译。vertPath / fragPath 为相对或绝对路径。
    bool Load(const std::string& vertPath, const std::string& fragPath)
    {
        std::string vertSrc = ReadFile(vertPath);
        std::string fragSrc = ReadFile(fragPath);
        if (vertSrc.empty() || fragSrc.empty())
            return false;

        GLuint vert = CompileShader(GL_VERTEX_SHADER,   vertSrc, vertPath);
        GLuint frag = CompileShader(GL_FRAGMENT_SHADER, fragSrc, fragPath);
        if (vert == 0 || frag == 0)
            return false;

        programID = glCreateProgram();
        glAttachShader(programID, vert);
        glAttachShader(programID, frag);
        glLinkProgram(programID);

        GLint linked = 0;
        glGetProgramiv(programID, GL_LINK_STATUS, &linked);
        if (!linked)
        {
            GLint len = 0;
            glGetProgramiv(programID, GL_INFO_LOG_LENGTH, &len);
            std::string log(len > 0 ? len : 1, '\0');
            glGetProgramInfoLog(programID, len, nullptr, &log[0]);
            std::cerr << "[Shader] Link error:\n" << log << std::endl;
            glDeleteProgram(programID);
            programID = 0;
        }

        glDeleteShader(vert);
        glDeleteShader(frag);
        return programID != 0;
    }

    void Use() const { glUseProgram(programID); }
    GLuint ID() const { return programID; }

    // ---- 常用 uniform 封装（按需取 location 并缓存）-------------------------
    void SetBool (const std::string& name, bool value)         { glUniform1i (Loc(name), (int)value); }
    void SetInt  (const std::string& name, int value)          { glUniform1i (Loc(name), value); }
    void SetFloat(const std::string& name, float value)         { glUniform1f (Loc(name), value); }
    void SetVec2 (const std::string& name, const glm::vec2& v)  { glUniform2fv(Loc(name), 1, &v.x); }
    void SetVec3 (const std::string& name, const glm::vec3& v) { glUniform3fv(Loc(name), 1, &v.x); }
    void SetVec4 (const std::string& name, const glm::vec4& v) { glUniform4fv(Loc(name), 1, &v.x); }
    void SetMat4 (const std::string& name, const glm::mat4& m)  { glUniformMatrix4fv(Loc(name), 1, GL_FALSE, &m[0][0]); }

private:
    GLuint programID = 0;
    std::unordered_map<std::string, GLint> locCache;

    GLint Loc(const std::string& name)
    {
        auto it = locCache.find(name);
        if (it != locCache.end()) return it->second;
        GLint loc = glGetUniformLocation(programID, name.c_str());
        locCache[name] = loc;
        return loc;
    }

    static std::string ReadFile(const std::string& path)
    {
        std::ifstream file(path, std::ios::in | std::ios::binary);
        if (!file.is_open())
        {
            std::cerr << "[Shader] Cannot open shader file: " << path << std::endl;
            return {};
        }
        std::ostringstream ss;
        ss << file.rdbuf();
        return ss.str();
    }

    static GLuint CompileShader(GLenum type, const std::string& src, const std::string& path)
    {
        GLuint shader = glCreateShader(type);
        const char* cstr = src.c_str();
        glShaderSource(shader, 1, &cstr, nullptr);
        glCompileShader(shader);

        GLint ok = 0;
        glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
        if (!ok)
        {
            GLint len = 0;
            glGetShaderiv(shader, GL_INFO_LOG_LENGTH, &len);
            std::string log(len > 0 ? len : 1, '\0');
            glGetShaderInfoLog(shader, len, nullptr, &log[0]);
            std::cerr << "[Shader] Compile error in " << path << ":\n" << log << std::endl;
            glDeleteShader(shader);
            return 0;
        }
        return shader;
    }
};
