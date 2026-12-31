#pragma once

#include "PairedWidget.h"
#include "LevelColorMixin.h"

namespace InfoWidgets
{

    class NoiseTextWidget final : public PairedWidget<TextWidget, LevelColorMixin>
    {
    public:
        std::string layoutSample() const override { return "100"; }
        std::string widgetConfigName() override;
        void update() override;
    };

    class NoiseIconWidget final : public PairedWidget<IconWidget, LevelColorMixin>
    {
    public:
        std::string widgetConfigName() override;
        void update() override;

    protected:
        bool hasConfigurableIcon() const override { return false; }
    };
}