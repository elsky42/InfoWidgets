#pragma once

#include "BaseTextWidget.h"

namespace InfoWidgets
{

    class HealthRegenTextWidget final : public TextWidget
    {
    public:
        std::string layoutSample() const override { return "00.0/s"; }
        std::string widgetConfigName() override;
        void update() override;
    };

    class HealthRegenIconWidget final : public IconWidget
    {
    public:
        HealthRegenIconWidget();
        std::string widgetConfigName() override;
    };
}
