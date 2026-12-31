#include "panel.hpp"

#include "engine/objects/phone.hpp"

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

using namespace engine;

Panel::Panel(GLFWwindow* window)
{
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;  // do not leave an imgui.ini behind
    ImGui::StyleColorsDark();
    ImGui::GetStyle().WindowRounding = 6.0f;
    ImGui::GetStyle().FrameRounding = 4.0f;
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");
}

Panel::~Panel()
{
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
}

bool Panel::wantsMouse()
{
    return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureMouse;
}

bool Panel::wantsKeyboard()
{
    return ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantTextInput;
}

static void drawWindControls(Settings& settings)
{
    Whirlpool& whirlpool = settings.whirlpool;

    ImGui::SeparatorText("Presets");
    const float core = whirlpool.core;
    if (ImGui::Button("Calm"))
    {
        whirlpool = {0.0f, 0.0f, core};
    }
    ImGui::SameLine();
    if (ImGui::Button("Whirlpool"))
    {
        whirlpool = {0.6f, 0.0f, core};
    }
    ImGui::SameLine();
    if (ImGui::Button("Drain"))
    {
        whirlpool = {0.8f, 1.4f, core};
    }
    ImGui::SameLine();
    if (ImGui::Button("Fountain"))
    {
        whirlpool = {0.8f, -1.4f, core};
    }

    ImGui::SeparatorText("Wind (1 = speed of light)");
    ImGui::SliderFloat("Swirl", &whirlpool.swirl, -3.0f, 3.0f, "%.2f",
                       ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Pull", &whirlpool.pull, -3.0f, 3.0f, "%.2f",
                       ImGuiSliderFlags_AlwaysClamp);
    ImGui::SliderFloat("Core size", &whirlpool.core, 0.5f, 4.0f, "%.2f",
                       ImGuiSliderFlags_AlwaysClamp);
    ImGui::Checkbox("Show wind on the floor", &settings.showWind);

    ImGui::Text("Fastest wind: %.2f", static_cast<double>(fastestWind(whirlpool)));
    const OneWayRing ring = findOneWayRing(whirlpool);
    if (ring.outer > 0.0f)
    {
        ImGui::TextColored(ImVec4(1.0f, 0.75f, 0.2f, 1.0f), "One-way ring: %.1f to %.1f units",
                           static_cast<double>(ring.inner), static_cast<double>(ring.outer));
        ImGui::TextUnformatted(whirlpool.pull > 0.0f ? "Light gets in but not out."
                                                     : "Light gets out but not in.");
    }
    else
    {
        ImGui::TextDisabled("Pull past 1 (or -1) for one-way sight.");
    }

}

static void drawMorphControls(Settings& settings)
{
    Morph& morph = settings.morph;
    ImGui::SeparatorText("Shape of space");
    if (ImGui::Button("Sol"))
    {
        morph.shape = -1.0f;
        settings.sweepMorph = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("H2 x R"))
    {
        morph.shape = 0.0f;
        settings.sweepMorph = false;
    }
    ImGui::SameLine();
    if (ImGui::Button("Hyperbolic##shape"))
    {
        morph.shape = 1.0f;
        settings.sweepMorph = false;
    }
    if (ImGui::SliderFloat("Shape", &morph.shape, -1.0f, 1.0f, "%.2f",
                           ImGuiSliderFlags_AlwaysClamp))
    {
        settings.sweepMorph = false;
    }
    ImGui::Checkbox("Sweep back and forth", &settings.sweepMorph);
    ImGui::SliderFloat("Curvature", &morph.strength, 0.0f, 0.4f, "%.2f",
                       ImGuiSliderFlags_AlwaysClamp);
    ImGui::TextDisabled("Shape only changes the blue (z) direction.");
}

static void drawTumbleControls(Settings& settings, const std::string& place)
{
    glm::vec3& moments = settings.moments;

    ImGui::SeparatorText("Bending");
    int flat = settings.flatCopy ? 1 : 0;
    ImGui::RadioButton("Tumbling light", &flat, 0);
    ImGui::SameLine();
    ImGui::RadioButton("Flat copy", &flat, 1);
    settings.flatCopy = flat == 1;
    ImGui::Checkbox("Fly straight ahead (F)", &settings.flyAhead);

    if (settings.flatCopy)
    {
        ImGui::TextDisabled("The same cubes and rods, but light goes");
        ImGui::TextDisabled("straight. Switch back and compare.");
    }
    else
    {
        ImGui::TextUnformatted("Where you are = how the phone is turned.");
        ImGui::Text("Now: %s", place.c_str());
        ImGui::TextDisabled("Fly ahead: your path is straight, and the");
        ImGui::TextDisabled("phone spins as if you had thrown it.");
    }

    ImGui::SeparatorText("Presets");
    if (ImGui::Button("Round"))
    {
        moments = glm::vec3(1.0f);
    }
    ImGui::SameLine();
    if (ImGui::Button("Twisted"))
    {
        moments = glm::vec3(1.0f, 1.0f, 0.3f);
    }
    ImGui::SameLine();
    if (ImGui::Button("Phone"))
    {
        moments = glm::vec3(0.25f, 1.0f, 1.2f);
    }
    ImGui::SameLine();
    if (ImGui::Button("Extreme"))
    {
        moments = glm::vec3(0.4f, 1.0f, 2.5f);
    }

    ImGui::SeparatorText("How hard it is to spin about");
    const char* names[] = {"Red axis", "Green axis", "Blue axis"};
    for (int i = 0; i < 3; ++i)
    {
        ImGui::SliderFloat(names[i], &moments[i], 0.2f, 4.0f, "%.2f",
                           ImGuiSliderFlags_AlwaysClamp | ImGuiSliderFlags_Logarithmic);
    }
    ImGui::TextDisabled("%s", canBeSolid(moments) ? "Light flips along the middle one of the three."
                                                  : "No real object could spin like this.");
}

static void drawQualityControls(Settings& settings)
{
    ImGui::SeparatorText("Quality");
    ImGui::Checkbox("Automatic resolution (60 fps)", &settings.autoResolution);
    ImGui::BeginDisabled(settings.autoResolution);
    ImGui::SliderFloat("Resolution", &settings.resolution, 0.25f, 2.0f, "%.2f",
                       ImGuiSliderFlags_AlwaysClamp);
    ImGui::EndDisabled();
    ImGui::SliderFloat("Ray step", &settings.stepSize, 0.03f, 0.40f, "%.2f",
                       ImGuiSliderFlags_AlwaysClamp);
}

Panel::Actions Panel::draw(Settings& settings, bool mouseCaptured, const std::string& place,
                           bool recording, const std::string& recordingStatus)
{
    // While the mouse steers the camera it must not hover or drag the panel, and the
    // panel must not bring back the cursor.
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

    Actions actions;
    ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowBgAlpha(0.85f);
    if (ImGui::Begin("Controls", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::PushItemWidth(190.0f);

        ImGui::SeparatorText("Look (P)");
        int look = static_cast<int>(settings.look);
        ImGui::RadioButton("Simple", &look, static_cast<int>(Look::Simple));
        ImGui::SameLine();
        ImGui::RadioButton("Pretty", &look, static_cast<int>(Look::Pretty));
        ImGui::SameLine();
        ImGui::RadioButton("Ugly", &look, static_cast<int>(Look::Ugly));
        settings.look = static_cast<Look>(look);
        if (settings.look != Look::Simple)
        {
            ImGui::Checkbox("Show hands (H)", &settings.showHands);
        }
        if (settings.look != Look::Simple && settings.space != Space::Tumble)
        {
            ImGui::Checkbox("Draw the grid on the ground", &settings.showGrid);
        }

        ImGui::SeparatorText("Space (G)");
        int space = static_cast<int>(settings.space);
        ImGui::RadioButton("Flat", &space, static_cast<int>(Space::Flat));
        ImGui::SameLine();
        ImGui::RadioButton("Hyperbolic", &space, static_cast<int>(Space::Hyperbolic));
        ImGui::SameLine();
        ImGui::RadioButton("Wind", &space, static_cast<int>(Space::Wind));
        ImGui::RadioButton("Morphing", &space, static_cast<int>(Space::Morph));
        ImGui::SameLine();
        ImGui::RadioButton("Tumbling", &space, static_cast<int>(Space::Tumble));
        settings.space = static_cast<Space>(space);

        if (settings.space == Space::Wind)
        {
            drawWindControls(settings);
        }
        else if (settings.space == Space::Morph)
        {
            drawMorphControls(settings);
        }
        else if (settings.space == Space::Tumble)
        {
            drawTumbleControls(settings, place);
        }
        if (settings.space != Space::Flat && settings.space != Space::Hyperbolic)
        {
            drawQualityControls(settings);
        }

        if (settings.space != Space::Tumble)
        {
            ImGui::SeparatorText("Movement");
            ImGui::Checkbox("Fly (V)", &settings.fly);
        }

        ImGui::Checkbox("Full screen (F11)", &settings.fullscreen);

        ImGui::SeparatorText("Sound");
        ImGui::Checkbox("Music (M)", &settings.music);
        ImGui::SliderFloat("Volume", &settings.musicVolume, 0.0f, 1.0f, "%.2f",
                           ImGuiSliderFlags_AlwaysClamp);

        ImGui::SeparatorText("Video");
        actions.record = ImGui::Button(recording ? "Stop recording (F9)" : "Record video (F9)");
        if (!recordingStatus.empty())
        {
            ImGui::TextUnformatted(recordingStatus.c_str());
        }

        ImGui::Separator();
        actions.backToStart = ImGui::Button("Back to start");
        ImGui::SameLine();
        actions.screenshot = ImGui::Button("Screenshot (F12)");
        ImGui::SameLine();
        ImGui::Text("%.0f fps", static_cast<double>(io.Framerate));
        ImGui::TextDisabled("%s", mouseCaptured ? "Esc: free the mouse"
                                                : "Tab: hide menu and play, Esc: quit");
        if (settings.space == Space::Tumble)
        {
            ImGui::TextDisabled("WASD: move, Space / Shift: up / down, Q / E: roll");
        }
        else if (settings.fly)
        {
            ImGui::TextDisabled("WASD: move, Space / Shift: up / down");
        }
        else
        {
            ImGui::TextDisabled("WASD: walk, Shift: run, Space: jump");
        }

        ImGui::PopItemWidth();
    }
    ImGui::End();

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
    return actions;
}
