#include "caption.hpp"

#include "design.hpp"
#include "shared/own_imgui.hpp"

#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>

using namespace engine;

static const float width = 640.0f;  // the same shape as the display in cinema.cpp
static const float height = 800.0f;
static const int sharpness = 2;  // pixels for each of these
static const float margin = 46.0f;

// The first of these that this computer has, or else the one inside of Dear ImGui.
static ImFont* findFont(std::initializer_list<const char*> paths)
{
    ImFontAtlas* fonts = ImGui::GetIO().Fonts;
    for (const char* path : paths)
    {
        std::error_code ignored;
        if (std::filesystem::exists(path, ignored))
        {
            return fonts->AddFontFromFileTTF(path, 24.0f);
        }
    }
    return fonts->AddFontDefaultVector();
}

Caption::Caption()
    : context(makeOwnContext())
{
    const UseContext use(context);
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.DisplaySize = ImVec2(width, height);
    io.DisplayFramebufferScale = ImVec2(sharpness, sharpness);
    font = findFont({"/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"});
    ImGui_ImplOpenGL3_Init("#version 330 core");

    glGenTextures(1, &texture);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, static_cast<GLsizei>(width) * sharpness, static_cast<GLsizei>(height) * sharpness, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glGenFramebuffers(1, &framebuffer);
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, texture, 0);
    const bool complete = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!complete)
    {
        throw std::runtime_error("cannot draw the caption");
    }
}

Caption::~Caption()
{
    {
        const UseContext use(context);
        ImGui_ImplOpenGL3_Shutdown();
    }
    ImGui::DestroyContext(context);
    glDeleteFramebuffers(1, &framebuffer);
    glDeleteTextures(1, &texture);
}

GLuint Caption::picture() const
{
    return texture;
}

void Caption::show(const Photos& photos, std::size_t index)
{
    const std::string wanted = index < photos.all().size() ? photos.all()[index].path + " " + std::to_string(photos.all().size()) : "";
    if (wanted == shown)
    {
        return;
    }
    shown = wanted;

    const UseContext use(context);
    ImGui::GetIO().DeltaTime = 1.0f / 60.0f;
    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
    write(photos, index);
    ImGui::Render();
    glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture);
    glGenerateMipmap(GL_TEXTURE_2D);
}

// "2027-01-01 00:27" -> "01.01.27, 00:27"
static std::string shortDate(const std::string& date)
{
    if (date.size() != 16)
    {
        return date;
    }
    return date.substr(8, 2) + "." + date.substr(5, 2) + "." + date.substr(2, 2) + ", " + date.substr(11);
}

void Caption::write(const Photos& photos, std::size_t index)
{
    ImDrawList* list = ImGui::GetBackgroundDrawList();
    const float middle = 0.5f * width;
    const auto gray = [](float light)
    {
        const int value = static_cast<int>(255.0f * light);
        return IM_COL32(value, value, value, 255);
    };
    const auto widthOf = [this](float size, const std::string& text, float apart)
    {
        return font->CalcTextSizeA(size, 1e6f, 0.0f, text.c_str()).x + apart * static_cast<float>(text.size() - 1);
    };

    // Letters with some air between them. "where" is 0 to begin at x, 0.5 for its middle and 1 to end there.
    const auto put = [&](float size, float x, float y, float where, const std::string& text, float light, float apart = 0.0f)
    {
        if (text.empty())
        {
            return;
        }
        x -= where * widthOf(size, text, apart);
        if (apart == 0.0f)
        {
            list->AddText(font, size, ImVec2(x, y), gray(light), text.c_str());
            return;
        }
        for (const char letter : text)
        {
            const std::string one(1, letter);
            list->AddText(font, size, ImVec2(x, y), gray(light), one.c_str());
            x += widthOf(size, one, 0.0f) + apart;
        }
    };
    const auto line = [&](float y)
    {
        list->AddLine(ImVec2(margin, y), ImVec2(width - margin, y), gray(0.30f), 1.5f);
    };

    if (index >= photos.all().size())
    {
        put(50.0f, middle, 330.0f, 0.5f, "No photos yet", 1.0f);
        line(420.0f);
        put(25.0f, middle, 446.0f, 0.5f, "Press the mouse wheel to take one", 0.75f);
        return;
    }
    const Photos::Photo& photo = photos.all()[index];
    const auto number = [](const char* format, double value)
    {
        char text[32];
        std::snprintf(text, sizeof(text), format, value);
        return std::string(text);
    };

    // The first photo ever taken is number 1, so a number always stays with its photo.
    put(66.0f, margin, 26.0f, 0.0f, "#" + std::to_string(index + 1), 1.0f);
    put(30.0f, width - margin, 62.0f, 1.0f, shortDate(photo.date), 0.75f);
    line(122.0f);

    // Names on the left, and what they are on the right.
    float y = 136.0f;
    const auto entry = [&](const std::string& name, const std::string& value)
    {
        put(31.0f, margin, y, 0.0f, name, 0.60f);
        put(31.0f, width - margin, y, 1.0f, value, 1.0f);
        y += 42.0f;
    };
    if (!photo.notes.plant)
    {
        for (const auto& [name, value] : photo.notes.facts)
        {
            entry(name, value);
        }
        return;
    }
    const PlantRecord& plant = *photo.notes.plant;
    const LSystem& system = plant.system;
    entry("Biome", plant.growth == Growth::Mold ? "Dark" : placeNames[plant.place]);
    entry("Space", plant.space == Space::Hyperbolic ? "hyperbolic" : "flat");
    entry("Steps", std::to_string(system.steps));
    entry("Angle", number("%.4g\u00b0", static_cast<double>(system.angle)));
    entry("Length", number("%.5g", static_cast<double>(system.step)));
    entry("Thickness", number("%.3g", static_cast<double>(system.thickness / usualThickness)));
    entry("Leaves", number("%.3g", static_cast<double>(system.leafSize / usualLeafSize)));
    entry("Variety", std::to_string(varietyOf(system.variation)));
    entry("Seed", std::to_string(system.variation.seed));
    line(y + 12.0f);
    y += 26.0f;

    // The rules, broken where a line is full, as they have no spaces. Long ones get smaller letters,
    // and only what does not even fit then is left out.
    std::vector<std::string> rules = {"Axiom " + system.axiom};
    for (const auto& [symbol, text] : system.rules)
    {
        rules.push_back(std::string(1, symbol) + " = " + text);
    }
    const float bottom = height - 24.0f;
    for (float size = 30.0f; ; size -= 2.0f)
    {
        std::vector<std::string> lines;
        for (const std::string& rule : rules)
        {
            std::string part;
            for (const char letter : rule)
            {
                if (!part.empty() && widthOf(size, part + letter, 1.0f) > width - 2.0f * margin)
                {
                    lines.push_back(part);
                    part.clear();
                }
                part += letter;
            }
            lines.push_back(part);
        }
        const float apart = 1.3f * size;
        if (size > 16.0f && y + apart * static_cast<float>(lines.size()) > bottom)
        {
            continue;
        }
        for (const std::string& text : lines)
        {
            if (y + apart > bottom)
            {
                break;
            }
            put(size, margin, y, 0.0f, text, 1.0f, 1.0f);
            y += apart;
        }
        return;
    }
}
