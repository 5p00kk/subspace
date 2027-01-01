#include "computer.hpp"

#include "engine/rendering/physarum_lab.hpp"
#include "shared/own_imgui.hpp"

#include <string>

using namespace engine;
using namespace tube;

Computer::Computer(PhysarumGrowth& ownGrowth)
    : growth(ownGrowth)
{
}

GLuint Computer::picture() const
{
    return tube.picture();
}

void Computer::onMouseButton(bool down)
{
    tube.onMouseButton(down);
}

void Computer::restart()
{
    growth.restart(rules);
}

void Computer::draw(GLuint mold, const std::optional<glm::vec2>& pointer, double seconds)
{
    const UseContext use(tube.context());
    tube.begin(pointer, seconds);

    const ImVec2 top = ImGui::GetCursorScreenPos();
    write(top.x, top.y, 1.0f, "MYXO-85");
    const std::string age = "STEP " + std::to_string(growth.age());
    write(width - margin - ImGui::CalcTextSize(age.c_str()).x, top.y, normal, age.c_str());
    ImGui::Dummy(ImVec2(1.0f, row));
    line();

    // The same picture as on the wall.
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float high = 124.0f;
    const float wide = high * static_cast<float>(PhysarumLab::screenWidth) / static_cast<float>(PhysarumLab::screenHeight);
    const ImVec2 from(0.5f * (width - wide), corner.y);
    const ImVec2 to(from.x + wide, from.y + high);
    ImDrawList* list = ImGui::GetWindowDrawList();
    list->AddImage(static_cast<ImTextureID>(mold), from, to, ImVec2(0.0f, 1.0f), ImVec2(1.0f, 0.0f));
    list->AddRect(from, to, bright(dim));
    ImGui::Dummy(ImVec2(1.0f, high + 6.0f));

    label("START FROM");
    const struct
    {
        const char* name;
        PhysarumStart start;
    } starts[] = {{"ALL OVER", PhysarumStart::Everywhere}, {"SQUARE", PhysarumStart::Square}, {"CIRCLE", PhysarumStart::Circle}};
    for (const auto& [name, start] : starts)
    {
        if (word(name, rules.start == start, start == PhysarumStart::Circle))
        {
            rules.start = start;
            restart();
        }
    }
    label("GROWTH");
    if (word(paused ? "GO ON" : "PAUSE", paused))
    {
        paused = !paused;
        growth.pause(paused);
    }
    if (word("RESTART", false, true))
    {
        restart();
    }

    ImGui::SetCursorScreenPos(ImVec2(margin, height - 2.5f * row - 12.0f));
    line();
    writeStatus(paused ? "PAUSED" : "GROWING", "LOOK AT A WORD AND CLICK");
    tube.end();
}
