#pragma once

#include "ColorConfig.h"
#include "PairedWidget.h"

namespace InfoWidgets
{
    class CarryWeightColorMixin
    {
    protected:
        void applyCarryWeightColor(std::optional<ImGuiMCP::ImVec4> &valueColor, float current, float max);
        void loadSettings(const toml::table &root, const std::string &section);
        void saveSettings(toml::table &root, const std::string &section);
        bool renderSettings();

        ImGuiMCP::ImVec4 _warningColor{1.0f, 0.85f, 0.0f, 1.0f};
        ImGuiMCP::ImVec4 _criticalColor{0.9f, 0.1f, 0.1f, 1.0f};
    };

    class CarryWeightTextWidget : public PairedWidget<TextWidget, CarryWeightColorMixin>
    {
    public:
        std::string layoutSample() const override { return "000 / 000"; }
        std::string widgetConfigName() override;
        void update() override;
    };

    class CarryWeightIconWidget : public PairedWidget<IconWidget, CarryWeightColorMixin>
    {
    public:
        CarryWeightIconWidget();
        std::string widgetConfigName() override;
        void update() override;
    };
}
