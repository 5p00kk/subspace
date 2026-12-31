#include "shared/menu.hpp"

#include "shared/widgets.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

Menu::Menu(GLFWwindow* window)
{
    // There may be another one already, which would stay the current one.
    ImGui::SetCurrentContext(ImGui::CreateContext());
    ImGui::GetIO().IniFilename = nullptr;  // do not leave an imgui.ini behind
    widgets::setStyle();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");
}

Menu::~Menu()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

bool Menu::wantsMouse()
{
    return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureMouse;
}

bool Menu::wantsKeyboard()
{
    return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantTextInput;
}

void Menu::ignoreInput()
{
    ImGuiIO& io = ImGui::GetIO();
    io.ClearEventsQueue();
    io.ClearInputKeys();
    io.ClearInputMouse();
}

void Menu::begin(bool mouseCaptured)
{
    // While the mouse steers the camera it must not hover or drag the menu, and the
    // menu must not bring back the cursor.
    const ImGuiConfigFlags mouseFlags = ImGuiConfigFlags_NoMouse | ImGuiConfigFlags_NoMouseCursorChange;
    ImGuiIO& io = ImGui::GetIO();
    if (mouseCaptured)
    {
        io.ConfigFlags |= mouseFlags;
    }
    else
    {
        io.ConfigFlags &= ~mouseFlags;
    }

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();
    if (mouseCaptured)
    {
        ImGui::SetWindowFocus(nullptr);  // stop typing, or the keys would not let us walk
    }
}

void Menu::end()
{
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}
