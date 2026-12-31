#include "ConfigUi.h"

#include <algorithm>

#include "PCH.h"
#include "SKSEMenuFramework.h"

namespace InfoWidgets::ConfigUi
{
    namespace
    {
        ImGuiMCP::ImVec2 available()
        {
            ImGuiMCP::ImVec2 size;
            ImGuiMCP::ImGui::GetContentRegionAvail(&size);
            return size;
        }

        float textWidth(const char *text)
        {
            ImGuiMCP::ImVec2 size;
            ImGuiMCP::ImGui::CalcTextSize(&size, text, nullptr, true, -1.0f);
            return size.x;
        }
    }

    void section(const char *title)
    {
        ImGuiMCP::ImGui::Spacing();
        ImGuiMCP::ImGui::SeparatorText(title);
    }

    void label(const char *text)
    {
        const float font = ImGuiMCP::ImGui::GetFontSize();
        const float start = ImGuiMCP::ImGui::GetCursorPosX();
        const float total = available().x;
        const float column = std::min(font * 11.0f, total * 0.5f);

        ImGuiMCP::ImGui::AlignTextToFramePadding();
        ImGuiMCP::ImGui::TextUnformatted(text);
        if (textWidth(text) + ImGuiMCP::ImGui::GetStyle()->ItemSpacing.x <= column)
            ImGuiMCP::ImGui::SameLine();
        ImGuiMCP::ImGui::SetCursorPosX(start + column);
        ImGuiMCP::ImGui::SetNextItemWidth(std::min(font * 7.0f, total - column));
    }

    void hint(const std::string &text, bool wrap)
    {
        auto tint = ImGuiMCP::ImGui::GetStyle()->Colors[ImGuiMCP::ImGuiCol_Text];
        tint.w *= 0.72f;
        ImGuiMCP::ImGui::PushStyleColor(ImGuiMCP::ImGuiCol_Text, tint);
        ImGuiMCP::ImGui::PushTextWrapPos(wrap ? 0.0f : -1.0f);
        ImGuiMCP::ImGui::TextUnformatted(text.c_str());
        ImGuiMCP::ImGui::PopTextWrapPos();
        ImGuiMCP::ImGui::PopStyleColor();
    }

    void setByContainer(const std::string &text, const Container &container, ConfigContext &context)
    {
        hint(text);
        ImGuiMCP::ImGui::PushID(text.c_str());
        if (ImGuiMCP::ImGui::Button(("Open " + container.name + "###open").c_str()))
            context.openContainer = container.id;
        ImGuiMCP::ImGui::PopID();
    }

    bool checkbox(const char *name, bool *value)
    {
        ImGuiMCP::ImGui::PushID(name);
        label(name);
        const bool changed = ImGuiMCP::ImGui::Checkbox("##value", value);
        ImGuiMCP::ImGui::PopID();
        return changed;
    }

    bool swatch(float *rgba)
    {
        return ImGuiMCP::ImGui::ColorEdit4(
            "##color", rgba,
            ImGuiMCP::ImGuiColorEditFlags_Float | ImGuiMCP::ImGuiColorEditFlags_NoInputs |
                ImGuiMCP::ImGuiColorEditFlags_AlphaBar | ImGuiMCP::ImGuiColorEditFlags_AlphaPreviewHalf);
    }

    bool color(const char *name, float *rgba)
    {
        ImGuiMCP::ImGui::PushID(name);
        label(name);
        const bool changed = swatch(rgba);
        ImGuiMCP::ImGui::PopID();
        return changed;
    }

    bool percent(const char *name, float *fraction, float speed, float minimum, float maximum)
    {
        ImGuiMCP::ImGui::PushID(name);
        label(name);
        float shown = *fraction * 100.0f;
        const bool changed = ImGuiMCP::ImGui::DragFloat("##value", &shown, speed, minimum, maximum, "%.2f %%");
        if (changed)
            *fraction = shown / 100.0f;
        ImGuiMCP::ImGui::PopID();
        return changed;
    }

    bool drawnPercent(const char *name, float *value, float scale, float speed, float minimum, float maximum)
    {
        if (scale <= 0.0f)
            scale = 1.0f;
        float drawn = *value * scale;
        const bool changed = percent(name, &drawn, speed, minimum, maximum);
        if (changed)
            *value = drawn / scale;
        return changed;
    }

    bool segments(int &selected, std::initializer_list<const char *> options)
    {
        bool changed = false;
        int index = 0;
        const float lineStart = ImGuiMCP::ImGui::GetCursorPosX();
        for (const char *option : options)
        {
            if (index > 0)
                continueLine(option, lineStart, 0.0f);

            const bool active = index == selected;
            if (active)
                ImGuiMCP::ImGui::PushStyleColor(ImGuiMCP::ImGuiCol_Button,
                                                ImGuiMCP::ImGui::GetStyle()->Colors[ImGuiMCP::ImGuiCol_ButtonActive]);
            const bool pressed = ImGuiMCP::ImGui::Button(option);
            if (active)
                ImGuiMCP::ImGui::PopStyleColor();

            if (pressed && !active)
            {
                selected = index;
                changed = true;
            }
            ++index;
        }
        return changed;
    }

    bool choice(const char *name, int &selected, std::initializer_list<const char *> options)
    {
        ImGuiMCP::ImGui::PushID(name);
        label(name);
        const bool changed = segments(selected, options);
        ImGuiMCP::ImGui::PopID();
        return changed;
    }

    void continueLine(const char *nextButton, float lineStart, float spacing)
    {
        ImGuiMCP::ImGui::SameLine(0.0f, spacing);
        if (available().x >= buttonWidth(nextButton))
            return;
        ImGuiMCP::ImGui::NewLine();
        ImGuiMCP::ImGui::SetCursorPosX(lineStart);
    }

    void rightAligned(float width)
    {
        const float slack = available().x - width;
        if (slack > 0.0f)
            ImGuiMCP::ImGui::SetCursorPosX(ImGuiMCP::ImGui::GetCursorPosX() + slack);
    }

    float buttonWidth(const char *text)
    {
        return textWidth(text) + ImGuiMCP::ImGui::GetStyle()->FramePadding.x * 2.0f;
    }
}
