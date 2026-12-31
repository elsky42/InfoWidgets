#pragma once

#include "BaseTextWidget.h"

namespace InfoWidgets
{

    class SeptimTextWidget final : public TextWidget
    {
    public:
        std::string layoutSample() const override { return "000000"; }
        std::string widgetConfigName() override;
        void update() override;
    };

    class SeptimIconWidget final : public IconWidget
    {
    public:
        SeptimIconWidget();
        std::string widgetConfigName() override;
    };
}
