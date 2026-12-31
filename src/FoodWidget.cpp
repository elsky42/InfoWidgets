#include <format>

#include <optional>
#include <toml++/toml.hpp>
#include "IconsFontAwesome6.h"
#include "ConfigUi.h"

#include "ColorConfig.h"
#include "FoodWidget.h"

namespace InfoWidgets
{

    void FoodNeedWidget::configure(const toml::table &root)
    {
        if (root.empty())
            return;
        TextWidget::configure(root);
        _lowColor = ColorConfig::loadColorFromConfig(root.at_path(widgetConfigName() + ".lowColor"), _lowColor);
        _criticalColor = ColorConfig::loadColorFromConfig(root.at_path(widgetConfigName() + ".criticalColor"), _criticalColor);
        _noneColor = ColorConfig::loadColorFromConfig(root.at_path(widgetConfigName() + ".noneColor"), _noneColor);
        _imbuedFoodColor = ColorConfig::loadColorFromConfig(root.at_path(widgetConfigName() + ".imbuedFoodColor"), _imbuedFoodColor);
    }

    void FoodNeedWidget::saveConfig(toml::table &root)
    {
        TextWidget::saveConfig(root);

        auto &section = *root.get_as<toml::table>(widgetConfigName());
        if (!section.contains("lowColor"))
            section.insert("lowColor", toml::table{});
        if (!section.contains("criticalColor"))
            section.insert("criticalColor", toml::table{});
        if (!section.contains("noneColor"))
            section.insert("noneColor", toml::table{});
        if (!section.contains("imbuedFoodColor"))
            section.insert("imbuedFoodColor", toml::table{});
        ColorConfig::saveColorToConfig(_lowColor, *section.get_as<toml::table>("lowColor"));
        ColorConfig::saveColorToConfig(_criticalColor, *section.get_as<toml::table>("criticalColor"));
        ColorConfig::saveColorToConfig(_noneColor, *section.get_as<toml::table>("noneColor"));
        ColorConfig::saveColorToConfig(_imbuedFoodColor, *section.get_as<toml::table>("imbuedFoodColor"));
    }

    bool FoodNeedWidget::renderAppearanceConfig()
    {
        bool changed = TextWidget::renderAppearanceConfig();
        changed |= ConfigUi::color(std::format("Under {:.0f} min", lowThreshold() / oneMinute).c_str(), &_lowColor.x);
        changed |= ConfigUi::color(std::format("Under {:.0f} min", criticalThreshold() / oneMinute).c_str(), &_criticalColor.x);
        changed |= ConfigUi::color("No effect active", &_noneColor.x);
        return changed;
    }

    bool MainCourseTextWidget::renderAppearanceConfig()
    {
        bool changed = FoodNeedWidget::renderAppearanceConfig();
        changed |= ConfigUi::color("Imbued food", &_imbuedFoodColor.x);
        return changed;
    }

    void FoodNeedWidget::update()
    {
        if (_unavailable)
            return;

        if (_keyword == nullptr)
        {
            auto *dataHandler = RE::TESDataHandler::GetSingleton();
            _keyword = dataHandler->LookupForm<RE::BGSKeyword>(keywordFormId(), esp());
            if (_keyword == nullptr)
            {
                SKSE::log::warn("{}: keyword not found in {}, widget will be hidden", widgetConfigName(), esp());
                _unavailable = true;
                return;
            }
        }
        auto remaining = getRemainingSeconds();
        if (remaining)
        {
            if (*remaining <= 0)
                _valueColor = std::nullopt;
            else if (*remaining <= criticalThreshold())
                _valueColor = _criticalColor;
            else if (*remaining <= lowThreshold())
                _valueColor = _lowColor;
            else
                _valueColor = std::nullopt;
        }
        else
        {
            _valueColor = _noneColor;
        }
    }

    std::optional<float> FoodNeedWidget::getRemainingSeconds()
    {
        auto *player = RE::PlayerCharacter::GetSingleton();
        if (!player)
            return std::nullopt;
        auto *magicTarget = player->AsMagicTarget();
        if (!magicTarget)
            return std::nullopt;
        auto *activeEffects = magicTarget->GetActiveEffectList();
        if (!activeEffects)
            return std::nullopt;
        std::optional<float> remaining = std::nullopt;
        for (auto *effect : *activeEffects)
        {
            if (!effect || !effect->GetBaseObject())
                continue;
            auto *base = effect->GetBaseObject();
            if (base->HasKeyword(_keyword))
            {
                float duration = effect->duration;
                float elapsed = effect->elapsedSeconds;
                if (duration > 0.0f)
                {
                    remaining = duration - elapsed;
                    break;
                }
            }
        }
        return remaining;
    }

    MainCourseTextWidget::MainCourseTextWidget()
    {
        _text = "M";
    }
    std::string MainCourseTextWidget::widgetConfigName() { return "MainCourseTextWidget"; }
    RE::FormID MainCourseTextWidget::keywordFormId() { return 0x04C73F; }
    std::string MainCourseTextWidget::esp() { return "3tweaks.esp"; }
    float MainCourseTextWidget::lowThreshold() { return fifteenMinutes; }
    float MainCourseTextWidget::criticalThreshold() { return fiveMinutes; }
    float MainCourseTextWidget::imbuedFoodDurationThreshold() { return oneDay; }

    void MainCourseTextWidget::update()
    {
        FoodNeedWidget::update();
        if (_unavailable)
            return;
        auto remaining = getRemainingSeconds();
        if (remaining && *remaining > imbuedFoodDurationThreshold())
            _valueColor = _imbuedFoodColor;
    }

    SnackTextWidget::SnackTextWidget()
    {
        _text = "S";
    }
    std::string SnackTextWidget::widgetConfigName() { return "SnackTextWidget"; }
    RE::FormID SnackTextWidget::keywordFormId() { return 0x194D50; }
    std::string SnackTextWidget::esp() { return "ftweaks.esp"; }
    float SnackTextWidget::lowThreshold() { return fiveMinutes; }
    float SnackTextWidget::criticalThreshold() { return oneMinute; }

    DrinkTextWidget::DrinkTextWidget()
    {
        _text = "D";
    }
    std::string DrinkTextWidget::widgetConfigName() { return "DrinkTextWidget"; }
    RE::FormID DrinkTextWidget::keywordFormId() { return 0x000A01; }
    std::string DrinkTextWidget::esp() { return "ftweaks.esp"; }
    float DrinkTextWidget::lowThreshold() { return fiveMinutes; }
    float DrinkTextWidget::criticalThreshold() { return oneMinute; }

    FoodIconWidget::FoodIconWidget()
    {
        _icon = _defaultIcon = ICON_FA_BOWL_FOOD;
    }
    std::string FoodIconWidget::widgetConfigName() { return "FoodIconWidget"; }
}
