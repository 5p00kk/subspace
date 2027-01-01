#pragma once

#include <imgui.h>

// While one of these exists, Dear ImGui's functions are about this context, and not the menu's.
class UseContext
{
public:
    explicit UseContext(ImGuiContext* context)
        : before(ImGui::GetCurrentContext())
    {
        ImGui::SetCurrentContext(context);
    }
    ~UseContext()
    {
        ImGui::SetCurrentContext(before);
    }
    UseContext(const UseContext&) = delete;
    UseContext& operator=(const UseContext&) = delete;

private:
    ImGuiContext* before;
};

// The first context ever made would also become the current one, which belongs to the menu.
inline ImGuiContext* makeOwnContext()
{
    ImGuiContext* before = ImGui::GetCurrentContext();
    ImGuiContext* context = ImGui::CreateContext();
    ImGui::SetCurrentContext(before);
    return context;
}
