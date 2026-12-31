#include "LevelColorMixin.h"
#include "ConfigUi.h"

namespace InfoWidgets
{
    void LevelColorMixin::applyLevelColor(std::optional<ImGuiMCP::ImVec4> &valueColor, float value)
    {
        if (value <= 0.0f)
            valueColor = std::nullopt;
        else if (value <= 25.0f)
            valueColor = _lowColor;
        else if (value <= 50.0f)
            valueColor = _mediumColor;
        else
            valueColor = _highColor;
    }

    void LevelColorMixin::loadSettings(const toml::table &root, const std::string &section)
    {
        _lowColor = ColorConfig::loadColorFromConfig(root.at_path(section + ".lowColor"), _lowColor);
        _mediumColor = ColorConfig::loadColorFromConfig(root.at_path(section + ".mediumColor"), _mediumColor);
        _highColor = ColorConfig::loadColorFromConfig(root.at_path(section + ".highColor"), _highColor);
    }

    void LevelColorMixin::saveSettings(toml::table &root, const std::string &section)
    {
        auto &sec = *root.get_as<toml::table>(section);
        if (!sec.contains("lowColor"))
            sec.insert("lowColor", toml::table{});
        if (!sec.contains("mediumColor"))
            sec.insert("mediumColor", toml::table{});
        if (!sec.contains("highColor"))
            sec.insert("highColor", toml::table{});
        ColorConfig::saveColorToConfig(_lowColor, *sec.get_as<toml::table>("lowColor"));
        ColorConfig::saveColorToConfig(_mediumColor, *sec.get_as<toml::table>("mediumColor"));
        ColorConfig::saveColorToConfig(_highColor, *sec.get_as<toml::table>("highColor"));
    }

    bool LevelColorMixin::renderSettings()
    {
        bool changed = ConfigUi::color("1 to 25", &_lowColor.x);
        changed |= ConfigUi::color("26 to 50", &_mediumColor.x);
        changed |= ConfigUi::color("Above 50", &_highColor.x);
        return changed;
    }
}
