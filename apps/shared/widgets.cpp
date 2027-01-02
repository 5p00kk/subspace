#include "shared/widgets.hpp"

#include "engine/core/gl.hpp"

#include <imgui_stdlib.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>

namespace widgets
{

static const ImVec4 textColor(0.86f, 0.82f, 0.77f, 1.0f);
static const ImVec4 dimColor(0.55f, 0.51f, 0.48f, 1.0f);
static const ImVec4 lineColor(0.31f, 0.28f, 0.27f, 1.0f);
static const ImVec4 accentColor(0.85f, 0.63f, 0.41f, 1.0f);
static const ImVec4 backColor(0.075f, 0.066f, 0.074f, 0.88f);

static const ImVec4 fieldColor(0.17f, 0.15f, 0.16f, 1.0f);

static const float textSize = 17.0f;
static const float smallSize = 14.0f;
static const float rowHeight = 27.0f;
static const float labelWidth = 96.0f;

static ImU32 color(const ImVec4& value)
{
    return ImGui::GetColorU32(value);  // includes the fading
}

static ImVec4 mix(const ImVec4& a, const ImVec4& b, float part)
{
    return ImVec4(a.x + (b.x - a.x) * part, a.y + (b.y - a.y) * part, a.z + (b.z - a.z) * part,
                  a.w + (b.w - a.w) * part);
}

// Moves gently from 0 to 1 and back. Each widget remembers its own.
static float ease(ImGuiID id, bool on)
{
    float& part = *ImGui::GetStateStorage()->GetFloatRef(id, on ? 1.0f : 0.0f);
    part += ((on ? 1.0f : 0.0f) - part) * (1.0f - std::exp(-11.0f * ImGui::GetIO().DeltaTime));
    return part;
}

static void write(const ImVec2& place, const ImVec4& tint, float size, const char* text)
{
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), size, place, color(tint), text);
}

static float widthOf(const char* text, float size)
{
    return ImGui::GetFont()->CalcTextSizeA(size, 1e6f, 0.0f, text).x;
}

static void writeKey(const ImVec2& corner, float width, float height, const char* key)
{
    if (key != nullptr)
    {
        write(ImVec2(corner.x + width - widthOf(key, smallSize), corner.y + 0.5f * (height - smallSize)),
              dimColor, smallSize, key);
    }
}

void setStyle()
{
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 14.0f;
    style.WindowBorderSize = 0.0f;
    style.WindowPadding = ImVec2(22.0f, 20.0f);
    style.ItemSpacing = ImVec2(0.0f, 0.0f);
    style.CellPadding = ImVec2(13.0f, 0.0f);
    style.FramePadding = ImVec2(8.0f, 4.0f);
    style.FrameRounding = 5.0f;
    style.Colors[ImGuiCol_WindowBg] = backColor;
    style.Colors[ImGuiCol_FrameBg] = fieldColor;
    style.Colors[ImGuiCol_TextSelectedBg] = ImVec4(accentColor.x, accentColor.y, accentColor.z, 0.35f);
    style.Colors[ImGuiCol_Text] = textColor;

    // Comes with Dear ImGui. Its built-in font does as well if this one is missing.
    ImFontAtlas* fonts = ImGui::GetIO().Fonts;
    if (std::filesystem::exists(MENU_FONT))
    {
        fonts->AddFontFromFileTTF(MENU_FONT, textSize);
    }
    else
    {
        fonts->AddFontDefault();
    }
}

bool beginMenu(const char* name, float width)
{
    // While hidden it is not drawn at all, so a gap in time means it was just opened.
    static double lastTime = -1.0;
    static float shown = 0.0f;
    const double now = glfwGetTime();
    if (now - lastTime > 0.5)
    {
        shown = 0.0f;
    }
    lastTime = now;
    shown += (1.0f - shown) * (1.0f - std::exp(-7.0f * std::min(ImGui::GetIO().DeltaTime, 0.03f)));

    ImGui::PushStyleVar(ImGuiStyleVar_Alpha, shown);
    ImGui::SetNextWindowPos(ImVec2(20.0f, 20.0f), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSizeConstraints(ImVec2(width, 0.0f), ImVec2(width, ImGui::GetIO().DisplaySize.y - 24.0f));
    return ImGui::Begin(name, nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoTitleBar |
                                           ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoNavInputs);  // Tab is not for its fields
}

void endMenu()
{
    ImGui::End();
    ImGui::PopStyleVar();
}

void gap(float height)
{
    ImGui::Dummy(ImVec2(0.0f, height));
}

bool beginColumns(const char* id)
{
    return ImGui::BeginTable(id, 2, ImGuiTableFlags_SizingStretchSame | ImGuiTableFlags_NoPadOuterX);
}

void nextCell()
{
    ImGui::TableNextColumn();
}

void endColumns()
{
    ImGui::EndTable();
}

void heading(const char* text, const char* key)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    write(ImVec2(corner.x, corner.y + 2.0f), dimColor, smallSize, text);
    writeKey(corner, width, smallSize + 4.0f, key);
    ImGui::Dummy(ImVec2(width, smallSize + 5.0f));
}

void note(const char* text, bool important)
{
    const float width = ImGui::GetContentRegionAvail().x;
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const ImVec2 size = ImGui::GetFont()->CalcTextSizeA(smallSize, 1e6f, width, text);
    ImGui::GetWindowDrawList()->AddText(ImGui::GetFont(), smallSize, ImVec2(corner.x, corner.y + 3.0f),
                                        color(important ? accentColor : dimColor), text, nullptr, width);
    ImGui::Dummy(ImVec2(width, size.y + 6.0f));
}

// One word of a row. "chosen" underlines it. Returns whether it was clicked.
static bool word(const char* text, bool chosen, bool last)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = widthOf(text, textSize);
    const float space = last ? 0.0f : 15.0f;
    const bool clicked = ImGui::InvisibleButton(text, ImVec2(width + space, rowHeight));
    const float bright = ease(ImGui::GetItemID(), chosen);
    const ImVec4 resting = ImGui::IsItemHovered() ? textColor : mix(dimColor, textColor, 0.35f);
    write(ImVec2(corner.x, corner.y + 4.0f), mix(resting, accentColor, bright), textSize, text);
    if (bright > 0.01f)
    {
        const float middle = corner.x + 0.5f * width;
        const float reach = 0.5f * width * bright;
        ImGui::GetWindowDrawList()->AddLine(ImVec2(middle - reach, corner.y + rowHeight - 2.0f),
                                            ImVec2(middle + reach, corner.y + rowHeight - 2.0f),
                                            color(accentColor), 1.5f);
    }
    if (!last)
    {
        ImGui::SameLine();
    }
    return clicked;
}

bool choice(const char* id, std::span<const char* const> names, int& chosen)
{
    const int count = static_cast<int>(names.size());
    const int before = chosen;
    ImGui::PushID(id);
    for (int i = 0; i < count; ++i)
    {
        if (word(names[i], i == before, i == count - 1))
        {
            chosen = i;
        }
    }
    ImGui::PopID();
    return chosen != before;
}

int presets(const char* id, std::span<const char* const> names)
{
    const int count = static_cast<int>(names.size());
    int clicked = -1;
    ImGui::PushID(id);
    for (int i = 0; i < count; ++i)
    {
        if (word(names[i], false, i == count - 1))
        {
            clicked = i;
        }
    }
    ImGui::PopID();
    return clicked;
}

void toggle(const char* label, const char* key, bool& on)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    if (ImGui::InvisibleButton(label, ImVec2(width, rowHeight)))
    {
        on = !on;
    }
    const float bright = ease(ImGui::GetItemID(), on);
    const ImVec4 resting = ImGui::IsItemHovered() ? textColor : mix(dimColor, textColor, 0.35f);

    // A small lamp in front: a ring when off, filled when on.
    ImDrawList* lines = ImGui::GetWindowDrawList();
    const ImVec2 lamp(corner.x + 5.0f, corner.y + 0.5f * rowHeight);
    lines->AddCircle(lamp, 4.0f, color(mix(lineColor, accentColor, bright)), 20, 1.3f);
    lines->AddCircleFilled(lamp, 4.0f * bright, color(accentColor), 20);
    write(ImVec2(corner.x + 19.0f, corner.y + 4.0f), mix(resting, textColor, bright), textSize, label);
    writeKey(corner, width, rowHeight, key);
}

bool action(const char* label, const char* key, bool highlighted)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const bool clicked = ImGui::InvisibleButton(label, ImVec2(width, rowHeight));
    const ImVec4 resting = ImGui::IsItemHovered() ? textColor : mix(dimColor, textColor, 0.55f);
    write(ImVec2(corner.x, corner.y + 4.0f), highlighted ? accentColor : resting, textSize, label);
    writeKey(corner, width, rowHeight, key);
    return clicked;
}

bool more(const char* label)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    const bool clicked = ImGui::InvisibleButton(label, ImVec2(width, rowHeight));
    const ImGuiID id = ImGui::GetItemID();
    bool* open = ImGui::GetStateStorage()->GetBoolRef(id, false);
    *open = *open != clicked;

    // An arrow that turns as it opens.
    const float angle = 1.5708f * ease(id + 1, *open);
    const ImVec2 middle(corner.x + width - 4.0f, corner.y + 0.5f * rowHeight);
    const auto turned = [&](float x, float y)
    {
        return ImVec2(middle.x + x * std::cos(angle) - y * std::sin(angle),
                      middle.y + x * std::sin(angle) + y * std::cos(angle));
    };
    const ImVec2 arrow[] = {turned(-2.0f, -4.0f), turned(2.0f, 0.0f), turned(-2.0f, 4.0f)};
    ImGui::GetWindowDrawList()->AddPolyline(arrow, 3, color(dimColor), 0, 1.4f);
    write(ImVec2(corner.x, corner.y + 4.0f), ImGui::IsItemHovered() ? textColor : dimColor, textSize, label);
    return *open;
}

// "step" is what values are rounded to, and "format" how they are shown.
static bool sliderIn(const char* label, float& value, float low, float high, bool even, float step,
                     const char* format)
{
    const float valueWidth = 42.0f;
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::InvisibleButton(label, ImVec2(width, rowHeight));
    const bool held = ImGui::IsItemActive();
    const float left = corner.x + labelWidth;
    const float right = corner.x + width - valueWidth;

    bool changed = false;
    if (held)
    {
        const float part = std::clamp((ImGui::GetIO().MousePos.x - left) / (right - left), 0.0f, 1.0f);
        const float wanted = even ? low * std::pow(high / low, part) : low + part * (high - low);
        const float rounded = std::clamp(std::round(wanted / step) * step, low, high);
        changed = rounded != value;
        value = rounded;
    }

    const float part = std::clamp(even ? std::log(value / low) / std::log(high / low)
                                       : (value - low) / (high - low), 0.0f, 1.0f);
    const float middle = corner.y + 0.5f * rowHeight;
    const float knob = left + part * (right - left);
    const float bright = ease(ImGui::GetItemID(), held || ImGui::IsItemHovered());
    ImDrawList* lines = ImGui::GetWindowDrawList();
    lines->AddLine(ImVec2(left, middle), ImVec2(right, middle), color(lineColor), 2.0f);
    lines->AddLine(ImVec2(left, middle), ImVec2(knob, middle), color(accentColor), 2.0f);
    lines->AddCircleFilled(ImVec2(knob, middle), 4.0f + 1.5f * bright, color(accentColor), 20);

    char number[16];
    std::snprintf(number, sizeof(number), format, static_cast<double>(value));
    write(ImVec2(corner.x, corner.y + 4.0f), mix(dimColor, textColor, 0.55f), textSize, label);
    writeKey(corner, width, rowHeight, number);
    return changed;
}

bool slider(const char* label, float& value, float low, float high, bool even)
{
    return sliderIn(label, value, low, high, even, 0.01f, "%.2f");
}

bool slider(const char* label, int& value, int low, int high)
{
    float number = static_cast<float>(value);
    const bool changed = sliderIn(label, number, static_cast<float>(low), static_cast<float>(high), false,
                                  1.0f, "%.0f");
    value = static_cast<int>(std::lround(number));
    return changed;
}

static bool editText(const char* id, std::string& text, float width)
{
    ImGui::SetNextItemWidth(width);
    return ImGui::InputText(id, &text, ImGuiInputTextFlags_EnterReturnsTrue);
}

bool field(const char* label, std::string& text)
{
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    write(ImVec2(corner.x, corner.y + 4.0f), mix(dimColor, textColor, 0.55f), textSize, label);
    ImGui::SetCursorScreenPos(ImVec2(corner.x + labelWidth, corner.y));
    ImGui::PushID(label);
    const bool entered = editText("##text", text, width - labelWidth);
    ImGui::PopID();
    gap(5.0f);
    return entered;
}

bool rule(const char* id, std::string& symbol, std::string& text, bool& removed)
{
    const float symbolWidth = 32.0f;
    const float equalsWidth = 26.0f;
    const float crossWidth = 24.0f;
    const ImVec2 corner = ImGui::GetCursorScreenPos();
    const float width = ImGui::GetContentRegionAvail().x;
    ImGui::PushID(id);
    bool entered = editText("##symbol", symbol, symbolWidth);
    write(ImVec2(corner.x + symbolWidth + 9.0f, corner.y + 4.0f), dimColor, textSize, "=");
    ImGui::SetCursorScreenPos(ImVec2(corner.x + symbolWidth + equalsWidth, corner.y));
    entered = editText("##text", text, width - symbolWidth - equalsWidth - crossWidth) || entered;
    ImGui::SetCursorScreenPos(ImVec2(corner.x + width - crossWidth, corner.y));
    removed = ImGui::InvisibleButton("remove", ImVec2(crossWidth, rowHeight));
    const ImVec4 tint = ImGui::IsItemHovered() ? accentColor : dimColor;
    write(ImVec2(corner.x + width - widthOf("x", textSize), corner.y + 4.0f), tint, textSize, "x");
    ImGui::PopID();
    gap(5.0f);
    return entered;
}

void title(const char* name, double drawingTime)
{
    char speed[48];
    std::snprintf(speed, sizeof(speed), "%.1f ms   %.0f fps", drawingTime,
                  static_cast<double>(ImGui::GetIO().Framerate));
    heading(name, speed);
    gap();
}

void volume(CommonSettings& settings)
{
    if (settings.music)
    {
        slider("Volume", settings.musicVolume, 0.0f, 1.0f);
    }
}

void keys(std::span<const Key> list)
{
    if (beginColumns("keys"))
    {
        for (const Key& entry : list)
        {
            nextCell();
            heading(entry.what, entry.key);
        }
        endColumns();
    }
}

} // namespace widgets
