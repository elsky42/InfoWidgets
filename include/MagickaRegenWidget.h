#pragma once

#include "BaseTextWidget.h"

namespace InfoWidgets
{

    class MagickaRegenTextWidget final : public TextWidget
    {
    public:
        std::string layoutSample() const override { return "00.0/s"; }
        std::string widgetConfigName() override;
        void update() override;
    };

    class MagickaRegenIconWidget final : public IconWidget
    {
    public:
        MagickaRegenIconWidget();
        std::string widgetConfigName() override;
    };
}
