#pragma once

#include "BaseTextWidget.h"

namespace InfoWidgets
{

    class StaminaRegenTextWidget final : public TextWidget
    {
    public:
        std::string layoutSample() const override { return "00.0/s"; }
        std::string widgetConfigName() override;
        void update() override;
    };

    class StaminaRegenIconWidget final : public IconWidget
    {
    public:
        StaminaRegenIconWidget();
        std::string widgetConfigName() override;
    };
}
