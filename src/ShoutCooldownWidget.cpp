#include <cmath>
#include <format>

#include "IconsFontAwesome6.h"
#include "ConfigUi.h"

#include "ShoutCooldownWidget.h"

namespace InfoWidgets
{
    float ShoutCooldownMixin::remainingShoutCooldown() const
    {
        auto *player = RE::PlayerCharacter::GetSingleton();
        float remaining = player ? player->GetVoiceRecoveryTime() : 0.0f;
        return remaining < 0.0f ? 0.0f : remaining;
    }

    void ShoutCooldownMixin::applyCooldownColor(std::optional<ImGuiMCP::ImVec4> &valueColor, float remaining)
    {
        if (remaining > 10.0f)
            valueColor = _highCooldownColor;
        else if (remaining > 5.0f)
            valueColor = _mediumCooldownColor;
        else if (remaining > 0.0f)
            valueColor = _lowCooldownColor;
        else
            valueColor = std::nullopt;
    }

    void ShoutCooldownMixin::loadSettings(const toml::table &root, const std::string &section)
    {
        _highCooldownColor = ColorConfig::loadColorFromConfig(root.at_path(section + ".highCooldownColor"), _highCooldownColor);
        _mediumCooldownColor = ColorConfig::loadColorFromConfig(root.at_path(section + ".mediumCooldownColor"), _mediumCooldownColor);
        _lowCooldownColor = ColorConfig::loadColorFromConfig(root.at_path(section + ".lowCooldownColor"), _lowCooldownColor);
        _hideWhenReady = root.at_path(section + ".hideWhenReady").value_or(_hideWhenReady);
        _requireShoutSelected = root.at_path(section + ".requireShoutSelected").value_or(_requireShoutSelected);
    }

    void ShoutCooldownMixin::saveSettings(toml::table &root, const std::string &section)
    {
        auto &sec = *root.get_as<toml::table>(section);
        if (!sec.contains("highCooldownColor"))
            sec.insert("highCooldownColor", toml::table{});
        if (!sec.contains("mediumCooldownColor"))
            sec.insert("mediumCooldownColor", toml::table{});
        if (!sec.contains("lowCooldownColor"))
            sec.insert("lowCooldownColor", toml::table{});
        ColorConfig::saveColorToConfig(_highCooldownColor, *sec.get_as<toml::table>("highCooldownColor"));
        ColorConfig::saveColorToConfig(_mediumCooldownColor, *sec.get_as<toml::table>("mediumCooldownColor"));
        ColorConfig::saveColorToConfig(_lowCooldownColor, *sec.get_as<toml::table>("lowCooldownColor"));
        sec.insert_or_assign("hideWhenReady", _hideWhenReady);
        sec.insert_or_assign("requireShoutSelected", _requireShoutSelected);
    }

    bool ShoutCooldownMixin::renderSettings()
    {
        bool changed = ConfigUi::checkbox("Hide when ready", &_hideWhenReady);
        changed |= ConfigUi::checkbox("Only with a shout selected", &_requireShoutSelected);
        changed |= ConfigUi::color("Over 10 s", &_highCooldownColor.x);
        changed |= ConfigUi::color("5 to 10 s", &_mediumCooldownColor.x);
        changed |= ConfigUi::color("Under 5 s", &_lowCooldownColor.x);
        return changed;
    }

    bool ShoutCooldownMixin::isShoutSelected() const
    {
        auto *player = RE::PlayerCharacter::GetSingleton();
        if (!player)
            return false;
        auto *selectedPower = player->GetActorRuntimeData().selectedPower;
        return selectedPower && selectedPower->As<RE::TESShout>() != nullptr;
    }

    std::string ShoutCooldownTextWidget::widgetConfigName() { return "ShoutCooldownTextWidget"; }

    void ShoutCooldownTextWidget::update()
    {
        const float remaining = remainingShoutCooldown();

        if ((remaining <= 0.0f && hideWhenReady()) || (requireShoutSelected() && !isShoutSelected()))
        {
            _text = "";
            return;
        }

        _text = std::format("{:.0f}", std::ceil(remaining));
        applyCooldownColor(_valueColor, remaining);
    }

    ShoutCooldownIconWidget::ShoutCooldownIconWidget()
    {
        _icon = _defaultIcon = ICON_FA_DRAGON;
    }

    std::string ShoutCooldownIconWidget::widgetConfigName() { return "ShoutCooldownIconWidget"; }

    void ShoutCooldownIconWidget::update()
    {
        const float remaining = remainingShoutCooldown();

        if ((remaining <= 0.0f && hideWhenReady()) || (requireShoutSelected() && !isShoutSelected()))
        {
            _text = "";
            return;
        }

        _text = _icon;
        applyCooldownColor(_valueColor, remaining);
    }
}
