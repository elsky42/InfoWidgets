#pragma once

#include "PairedWidget.h"
#include "LevelColorMixin.h"

namespace InfoWidgets
{
    float GetPlayerLightLevel();

    class LightTextWidget final : public PairedWidget<TextWidget, LevelColorMixin>
    {
    public:
        std::string layoutSample() const override { return "000"; }
        std::string widgetConfigName() override;
        void update() override;

    protected:
        float pollingIntervalSeconds() const override { return 0.25f; }
    };

    class LightIconWidget final : public PairedWidget<IconWidget, LevelColorMixin>
    {
    public:
        std::string widgetConfigName() override;
        void update() override;

    protected:
        bool hasConfigurableIcon() const override { return false; }
        float pollingIntervalSeconds() const override { return 0.25f; }
    };
}