#include <format>

#include "SpellCostWidget.h"
#include "ConfigUi.h"
#include "PerkEntryPointExtenderAPI.h"

namespace InfoWidgets
{
    std::optional<float> equippedSpellCost(bool isOffHand, RE::ActorValue targetAV)
    {
        auto *player = RE::PlayerCharacter::GetSingleton();
        if (!player)
            return std::nullopt;

        auto *handItem = player->GetEquippedObject(isOffHand);
        if (!handItem)
            return std::nullopt;

        auto *spell = handItem->As<RE::SpellItem>();
        if (!spell)
            return std::nullopt;

        if (targetAV == RE::ActorValue::kMagicka)
            return spell->CalculateMagickaCost(player);

        static RE::BGSKeyword *healthKeyword = nullptr;
        static RE::BGSKeyword *staminaKeyword = nullptr;
        if (!healthKeyword || !staminaKeyword)
        {
            auto *handler = RE::TESDataHandler::GetSingleton();
            healthKeyword = handler->LookupForm<RE::BGSKeyword>(0x006090, "FTweaks.esp");
            staminaKeyword = handler->LookupForm<RE::BGSKeyword>(0x006091, "FTweaks.esp");
        }

        auto *keyword = targetAV == RE::ActorValue::kHealth    ? healthKeyword
                        : targetAV == RE::ActorValue::kStamina ? staminaKeyword
                                                                : nullptr;
        if (!keyword)
            return 0.0f;

        float total = 0.0f;
        for (auto *effect : spell->effects)
        {
            if (!effect || !effect->baseEffect)
                continue;
            if (effect->baseEffect->HasKeyword(keyword))
                total += effect->effectItem.magnitude;
        }

        // aTweaks (github.com/MaybeAsrak/MagicUtils) implements blood-magic
        // spell costs by running this same raw magnitude through
        // PerkEntryPointExtender's kModSpellCost entry point on the
        // "SpellCosts" category before deducting it (channel 3 = stamina,
        // channel 4 = health) -- that's the hook point any cost-modifying
        // perks register against, so mirror it here to show the cost the
        // player will actually pay rather than the unmodified magnitude.
        if (total > 0.0f)
        {
            const std::uint8_t channel = targetAV == RE::ActorValue::kStamina ? 3 : 4;
            RE::HandleEntryPoint(RE::PerkEntryPoint::kModSpellCost, player, &total, "SpellCosts", channel, {spell});
        }
        return total;
    }

    void SpellCostMixin::configureHideWhenZero(const toml::table &root, const std::string &section)
    {
        _hideWhenZero = root.at_path(section + ".hideWhenZero").value_or(_hideWhenZero);
    }

    void SpellCostMixin::saveHideWhenZero(toml::table &root, const std::string &section)
    {
        root.get_as<toml::table>(section)->insert_or_assign("hideWhenZero", _hideWhenZero);
    }

    bool SpellCostMixin::renderHideWhenZero()
    {
        return ConfigUi::checkbox("Hide when zero", &_hideWhenZero);
    }

    void SpellCostMixin::configureCannotCastColor(const toml::table &root, const std::string &section)
    {
        _cannotCastColor = ColorConfig::loadColorFromConfig(root.at_path(section + ".cannotCastColor"), _cannotCastColor);
    }

    void SpellCostMixin::saveCannotCastColor(toml::table &root, const std::string &section)
    {
        auto &sec = *root.get_as<toml::table>(section);
        if (!sec.contains("cannotCastColor"))
            sec.insert("cannotCastColor", toml::table{});
        ColorConfig::saveColorToConfig(_cannotCastColor, *sec.get_as<toml::table>("cannotCastColor"));
    }

    bool SpellCostMixin::renderCannotCastColor()
    {
        return ConfigUi::color("Cannot cast color", &_cannotCastColor.x);
    }

    void SpellCostTextWidget::configure(const toml::table &root)
    {
        TextWidget::configure(root);
        configureHideWhenZero(root, widgetConfigName());
        configureCannotCastColor(root, widgetConfigName());
    }

    void SpellCostTextWidget::saveConfig(toml::table &root)
    {
        TextWidget::saveConfig(root);
        saveHideWhenZero(root, widgetConfigName());
        saveCannotCastColor(root, widgetConfigName());
    }

    bool SpellCostTextWidget::renderAppearanceConfig()
    {
        bool changed = TextWidget::renderAppearanceConfig();
        changed |= renderCannotCastColor();
        return changed;
    }

    bool SpellCostTextWidget::renderVisibilityConfig()
    {
        bool changed = false;
        changed |= renderHideWhenZero();
        return changed;
    }

    void SpellCostTextWidget::update()
    {
        auto cost = equippedSpellCost(_isOffHand, targetActorValue());
        if (!cost || (hideWhenZero() && *cost <= 0.0f))
        {
            _text = "";
            _valueColor = std::nullopt;
            return;
        }
        _text = std::format("{:.0f}", *cost);

        auto *player = RE::PlayerCharacter::GetSingleton();
        const float current = player ? player->AsActorValueOwner()->GetActorValue(targetActorValue()) : 0.0f;
        _valueColor = current < *cost ? std::optional(_cannotCastColor) : std::nullopt;
    }

    MainHandHealthCostTextWidget::MainHandHealthCostTextWidget()
    {
        _color = {0.9f, 0.1f, 0.1f, 1.0f};
        _cannotCastColor = {0.35f, 0.05f, 0.05f, 1.0f};
    }

    std::string MainHandHealthCostTextWidget::widgetConfigName() { return "MainHandHealthCostTextWidget"; }

    OffHandHealthCostTextWidget::OffHandHealthCostTextWidget()
    {
        _isOffHand = true;
        _color = {0.9f, 0.1f, 0.1f, 1.0f};
        _cannotCastColor = {0.35f, 0.05f, 0.05f, 1.0f};
    }

    std::string OffHandHealthCostTextWidget::widgetConfigName() { return "OffHandHealthCostTextWidget"; }

    MainHandStaminaCostTextWidget::MainHandStaminaCostTextWidget()
    {
        _color = {0.2f, 0.8f, 0.2f, 1.0f};
        _cannotCastColor = {0.08f, 0.3f, 0.08f, 1.0f};
    }

    std::string MainHandStaminaCostTextWidget::widgetConfigName() { return "MainHandStaminaCostTextWidget"; }

    OffHandStaminaCostTextWidget::OffHandStaminaCostTextWidget()
    {
        _isOffHand = true;
        _color = {0.2f, 0.8f, 0.2f, 1.0f};
        _cannotCastColor = {0.08f, 0.3f, 0.08f, 1.0f};
    }

    std::string OffHandStaminaCostTextWidget::widgetConfigName() { return "OffHandStaminaCostTextWidget"; }

    MainHandMagickaCostTextWidget::MainHandMagickaCostTextWidget()
    {
        _color = {0.2f, 0.4f, 0.9f, 1.0f};
        _cannotCastColor = {0.08f, 0.15f, 0.35f, 1.0f};
    }

    std::string MainHandMagickaCostTextWidget::widgetConfigName() { return "MainHandMagickaCostTextWidget"; }

    OffHandMagickaCostTextWidget::OffHandMagickaCostTextWidget()
    {
        _isOffHand = true;
        _color = {0.2f, 0.4f, 0.9f, 1.0f};
        _cannotCastColor = {0.08f, 0.15f, 0.35f, 1.0f};
    }

    std::string OffHandMagickaCostTextWidget::widgetConfigName() { return "OffHandMagickaCostTextWidget"; }
}
