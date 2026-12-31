#pragma once

#include <optional>

#include "BaseTextWidget.h"

namespace InfoWidgets
{
    std::optional<float> equippedSpellCost(bool isOffHand, RE::ActorValue targetAV);

    class SpellCostMixin
    {
    protected:
        bool hideWhenZero() const { return _hideWhenZero; }
        void configureHideWhenZero(const toml::table &root, const std::string &section);
        void saveHideWhenZero(toml::table &root, const std::string &section);
        bool renderHideWhenZero();

        void configureCannotCastColor(const toml::table &root, const std::string &section);
        void saveCannotCastColor(toml::table &root, const std::string &section);
        bool renderCannotCastColor();

        ImGuiMCP::ImVec4 _cannotCastColor{0.3f, 0.3f, 0.3f, 1.0f};

    private:
        bool _hideWhenZero{false};
    };

    class SpellCostTextWidget : public TextWidget, public SpellCostMixin
    {
    public:
        std::string layoutSample() const override { return "000"; }
        bool hasStatusColors() const override { return true; }
        void configure(const toml::table &root) override;
        void saveConfig(toml::table &root) override;
        bool renderAppearanceConfig() override;
        bool renderVisibilityConfig() override;
        void update() override;

    protected:
        virtual RE::ActorValue targetActorValue() const = 0;
        bool _isOffHand{false};
    };

    class MainHandHealthCostTextWidget final : public SpellCostTextWidget
    {
    public:
        MainHandHealthCostTextWidget();
        std::string widgetConfigName() override;

    protected:
        RE::ActorValue targetActorValue() const override { return RE::ActorValue::kHealth; }
    };

    class OffHandHealthCostTextWidget final : public SpellCostTextWidget
    {
    public:
        OffHandHealthCostTextWidget();
        std::string widgetConfigName() override;

    protected:
        RE::ActorValue targetActorValue() const override { return RE::ActorValue::kHealth; }
    };

    class MainHandStaminaCostTextWidget final : public SpellCostTextWidget
    {
    public:
        MainHandStaminaCostTextWidget();
        std::string widgetConfigName() override;

    protected:
        RE::ActorValue targetActorValue() const override { return RE::ActorValue::kStamina; }
    };

    class OffHandStaminaCostTextWidget final : public SpellCostTextWidget
    {
    public:
        OffHandStaminaCostTextWidget();
        std::string widgetConfigName() override;

    protected:
        RE::ActorValue targetActorValue() const override { return RE::ActorValue::kStamina; }
    };

    class MainHandMagickaCostTextWidget final : public SpellCostTextWidget
    {
    public:
        MainHandMagickaCostTextWidget();
        std::string widgetConfigName() override;

    protected:
        RE::ActorValue targetActorValue() const override { return RE::ActorValue::kMagicka; }
    };

    class OffHandMagickaCostTextWidget final : public SpellCostTextWidget
    {
    public:
        OffHandMagickaCostTextWidget();
        std::string widgetConfigName() override;

    protected:
        RE::ActorValue targetActorValue() const override { return RE::ActorValue::kMagicka; }
    };
}
