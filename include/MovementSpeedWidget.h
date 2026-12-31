#pragma once

#include "BaseTextWidget.h"

namespace InfoWidgets
{

    class MovementSpeedTextWidget final : public TextWidget
    {
    public:
        std::string layoutSample() const override { return "000"; }
        std::string widgetConfigName() override;
        void update() override;
    };

    class MovementSpeedIconWidget final : public IconWidget
    {
    public:
        MovementSpeedIconWidget();
        std::string widgetConfigName() override;
    };
}
