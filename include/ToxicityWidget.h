#pragma once

#include "ColorConfig.h"
#include "PairedWidget.h"

namespace InfoWidgets
{
    class ToxicityColorMixin
    {
    protected:
        bool fetchToxicityData(float &used, float &max, const std::string &widgetName);
        void applyToxicityColor(std::optional<ImGuiMCP::ImVec4> &valueColor, float used, float max);
        void loadSettings(const toml::table &root, const std::string &section);
        void saveSettings(toml::table &root, const std::string &section);
        bool renderSettings();

        bool hideWhenZero() const { return _hideWhenZero; }

        ImGuiMCP::ImVec4 _warningColor{1.0f, 0.85f, 0.0f, 1.0f};
        ImGuiMCP::ImVec4 _dangerColor{0.9f, 0.1f, 0.1f, 1.0f};
        ImGuiMCP::ImVec4 _overdoseColor{0.6f, 0.0f, 0.9f, 1.0f};

    private:
        RE::TESGlobal *_toxicitySlotsAvailable{nullptr};
        bool _unavailable{false};
        bool _hideWhenZero{false};
    };

    class ToxicityTextWidget : public PairedWidget<TextWidget, ToxicityColorMixin>
    {
    public:
        std::string layoutSample() const override { return "00 / 00"; }
        std::string widgetConfigName() override;
        void update() override;
    };

    class ToxicityIconWidget : public PairedWidget<IconWidget, ToxicityColorMixin>
    {
    public:
        ToxicityIconWidget();
        std::string widgetConfigName() override;
        void update() override;
    };
}
