#pragma once

#include "BaseTextWidget.h"

namespace InfoWidgets
{

    class SpellPowerTextWidget final : public TextWidget
    {
    public:
        std::string layoutSample() const override { return "000%"; }
        std::string widgetConfigName() override;
        void update() override;
    };

    class SpellPowerIconWidget final : public IconWidget
    {
    public:
        SpellPowerIconWidget();
        std::string widgetConfigName() override;
    };
}
