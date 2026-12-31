#pragma once

#include <optional>

#include "PairedWidget.h"

namespace InfoWidgets
{
    struct WeaponCharge
    {
        float remaining;
        float total;
    };

    std::optional<WeaponCharge> equippedWeaponCharge(bool isOffHand);

    class ChargeMixin
    {
    protected:
        void applyChargeColor(std::optional<ImGuiMCP::ImVec4> &valueColor, float remaining, float total);
        void loadSettings(const toml::table &root, const std::string &section);
        void saveSettings(toml::table &root, const std::string &section);
        bool renderSettings();

        ImGuiMCP::ImVec4 _fullColor{1.0f, 1.0f, 1.0f, 1.0f};
        ImGuiMCP::ImVec4 _lowColor{1.0f, 0.85f, 0.0f, 1.0f};
        ImGuiMCP::ImVec4 _emptyColor{0.9f, 0.1f, 0.1f, 1.0f};
    };

    class ChargeTextWidget : public PairedWidget<TextWidget, ChargeMixin>
    {
    public:
        std::string layoutSample() const override { return "0000 / 0000"; }
        void update() override;

    protected:
        bool hasConfigurableColor() const override { return false; }
        float pollingIntervalSeconds() const override { return 0.2f; }
        bool _isOffHand{false};
    };

    class MainHandChargeTextWidget final : public ChargeTextWidget
    {
    public:
        std::string widgetConfigName() override;
    };

    class OffHandChargeTextWidget final : public ChargeTextWidget
    {
    public:
        OffHandChargeTextWidget();
        std::string widgetConfigName() override;
    };

    class ChargeIconWidget : public PairedWidget<IconWidget, ChargeMixin>
    {
    public:
        ChargeIconWidget();
        void update() override;

    protected:
        bool hasConfigurableColor() const override { return false; }
        float pollingIntervalSeconds() const override { return 0.2f; }
        bool _isOffHand{false};
    };

    class MainHandChargeIconWidget final : public ChargeIconWidget
    {
    public:
        std::string widgetConfigName() override;
    };

    class OffHandChargeIconWidget final : public ChargeIconWidget
    {
    public:
        OffHandChargeIconWidget();
        std::string widgetConfigName() override;
    };
}
