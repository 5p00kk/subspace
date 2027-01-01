#include "engine/core/shader.hpp"

#include "engine/core/look.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace engine
{

static std::string shaderFolder = ENGINE_SHADER_FOLDER;

void setShaderFolder(const std::string& folder)
{
    shaderFolder = folder;
}

static std::string readFile(const std::string& path)
{
    std::ifstream file(path);
    if (!file)
    {
        throw std::runtime_error("cannot open " + path);
    }
    std::ostringstream text;
    text << file.rdbuf();
    return text.str();
}

static GLuint compileShader(GLenum type, const std::vector<std::string>& fileNames, Look look)
{
    std::string allNames;
    std::vector<std::string> sources;
    for (const std::string& fileName : fileNames)
    {
        allNames += (allNames.empty() ? "" : " + ") + fileName;
        sources.push_back("#line 1 " + std::to_string(sources.size()) + "\n" + readFile(shaderFolder + "/" + fileName));
    }

    // The version must come first, before our constants.
    const std::string version = "#version 330 core\n";
    const std::string constants =
        std::string("#define simpleLook ") + (look == Look::Simple ? "true" : "false") +
        "\n#define inDesert " + (look == Look::Pretty ? "true" : "false") +
        "\n#define ugly " + (look == Look::Ugly ? "true" : "false") +
        "\n#define jungle " + (look == Look::Jungle ? "true" : "false") +
        "\n#define lab " + (look == Look::Lab ? "true" : "false") +
        "\n#define onMoon " + (look == Look::Moon ? "true" : "false") +
        "\n#define onMountain " + (look == Look::Mountain ? "true" : "false") +
        "\n#define dark " + (look == Look::Dark ? "true" : "false") + "\n";
    sources.insert(sources.begin(), version + constants);

    // Error messages start with the number of the file, counting from 0.
    std::vector<const char*> sourcePointers;
    for (const std::string& source : sources)
    {
        sourcePointers.push_back(source.c_str());
    }

    GLuint shader = glCreateShader(type);
    glShaderSource(shader, static_cast<GLsizei>(sourcePointers.size()), sourcePointers.data(),
                   nullptr);
    glCompileShader(shader);

    GLint ok = GL_FALSE;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok)
    {
        char log[2048] = "";
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        throw std::runtime_error(allNames + " failed to compile:\n" + log);
    }
    return shader;
}

GLuint loadProgram(const std::vector<std::string>& vertexFiles,
                   const std::vector<std::string>& fragmentFiles, Look look,
                   const std::vector<const char*>& kept)
{
    GLuint vertex = compileShader(GL_VERTEX_SHADER, vertexFiles, look);
    GLuint fragment = compileShader(GL_FRAGMENT_SHADER, fragmentFiles, look);

    GLuint program = glCreateProgram();
    glAttachShader(program, vertex);
    glAttachShader(program, fragment);
    if (!kept.empty())
    {
        glTransformFeedbackVaryings(program, static_cast<GLsizei>(kept.size()), kept.data(), GL_INTERLEAVED_ATTRIBS);
    }
    glLinkProgram(program);

    // The linked program keeps what it needs.
    glDeleteShader(vertex);
    glDeleteShader(fragment);

    GLint ok = GL_FALSE;
    glGetProgramiv(program, GL_LINK_STATUS, &ok);
    if (!ok)
    {
        char log[2048] = "";
        glGetProgramInfoLog(program, sizeof(log), nullptr, log);
        throw std::runtime_error(vertexFiles.back() + " + " + fragmentFiles.back() + " failed to link:\n" + log);
    }
    return program;
}

} // namespace engine
