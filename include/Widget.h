#pragma once

#include <cctype>
#include <optional>
#include <utility>
#include <string_view>

#include <PCH.h>
#include "ColorConfig.h"
#include "ConfigUi.h"
#include "D3DRenderer.h"
#include "DrawUtils.h"
#include "WidgetContainer.h"
#include "WidgetGeometry.h"


namespace InfoWidgets
{
    struct GroupModifiers
    {
        std::optional<ImGuiMCP::ImVec2> position{std::nullopt};
        float laidOutWidth{0.0f};
        std::optional<LayoutAlign> textAlign{std::nullopt};
        float sizeScale{1.0f};
        std::optional<ImGuiMCP::ImVec4> color{std::nullopt};
    };

    namespace WidgetNames
    {
        inline std::string prettify(std::string name)
        {
            constexpr std::string_view suffix = "Widget";
            if (name.size() > suffix.size() && name.ends_with(suffix))
                name.erase(name.size() - suffix.size());

            std::string out;
            out.reserve(name.size() + 8);
            for (std::size_t i = 0; i < name.size(); ++i)
            {
                const bool upper = std::isupper(static_cast<unsigned char>(name[i])) != 0;
                const bool prevLower = i > 0 && std::islower(static_cast<unsigned char>(name[i - 1])) != 0;
                if (upper && prevLower)
                    out.push_back(' ');
                out.push_back(name[i]);
            }
            return out;
        }

    }

    class Widget
    {
    public:
        virtual void configure(const toml::table &root) = 0;
        virtual bool renderConfig(ConfigContext &context) = 0;
        virtual std::string widgetConfigName() = 0;
        virtual void saveConfig(toml::table &root) = 0;
        virtual void updateAndRender(float deltaTime) = 0;
        virtual void renderConfigOverlay() = 0;
        virtual float widgetSize() const = 0;
        virtual void disable() {}
        virtual bool isEnabled() const = 0;
        virtual void setEnabled(bool enabled) = 0;
        virtual bool isOnlyInCombat() const = 0;
        virtual void setBaseSize(float size) = 0;
        virtual void setBasePosition(const ImGuiMCP::ImVec2 &position) = 0;

        virtual std::string displayName() { return WidgetNames::prettify(widgetConfigName()); }
        virtual void applyGroupModifiers(const GroupModifiers &mods) = 0;
        virtual ImGuiMCP::ImVec2 basePosition() const = 0;
        virtual float baseSize() const = 0;
        virtual void bakeLayout() = 0;
        virtual void setPartner(Widget *partner) = 0;
        virtual Widget *partner() const = 0;
        virtual void shareWithPartner() = 0;
        virtual void loadShared(const toml::table &, const std::string & /*section*/) {}
        virtual void saveShared(toml::table &, const std::string & /*section*/) {}
        virtual bool isIcon() const { return false; }
        virtual bool isShowing() const = 0;
        // Widest rendering this widget can produce, used to hold its slot in a
        // layout while it is hidden or showing a shorter value.
        virtual std::string layoutSample() const { return {}; }
        virtual std::optional<WidgetMetrics> measureForLayout(float atSize, bool steadyWidth) = 0;
        virtual float layoutSampleWidth(float atSize) = 0;
        virtual std::optional<LayoutRect> drawnRect() = 0;
    };

    // ---- Pure mixins (no Widget base – no diamond) ----
    // Each mixin receives the section name explicitly so it has no hidden
    // dependency on widgetConfigName() from a virtual base.

    class PollingMixin
    {
    public:
        void configure(const toml::table &root, const std::string &section)
        {
            if (root.empty())
                return;
            _enabled = root.at_path(section + ".enabled").value_or(false);
            _onlyInCombat = root.at_path(section + ".onlyInCombat").value_or(false);
        }

        void saveConfig(toml::table &root, const std::string &section)
        {
            if (!root.contains(section))
                root.insert(section, toml::table{{"enabled", true}});
            auto &sec = *root.get_as<toml::table>(section);
            sec.insert_or_assign("enabled", _enabled);
            sec.insert_or_assign("onlyInCombat", _onlyInCombat);
        }

        bool renderConfig()
        {
            return ConfigUi::checkbox("Only in combat", &_onlyInCombat);
        }

        bool shouldRun() const
        {
            if (!_enabled)
                return false;
            if (!_onlyInCombat)
                return true;
            auto *player = RE::PlayerCharacter::GetSingleton();
            return player && player->IsInCombat();
        }

    protected:
        bool _enabled{false};
        bool _onlyInCombat{false};

    private:
        float _deltaTime{0.0f};

        // Tick returns true when an update is due (every intervalSeconds).
        friend class BaseTextWidget;
        bool tick(float dt, float intervalSeconds)
        {
            _deltaTime += dt;
            if (_deltaTime >= intervalSeconds)
            {
                _deltaTime = 0.0f;
                return true;
            }
            return false;
        }
    };

    class RectMixin
    {
    public:
        void configure(const toml::table &root, const std::string &section)
        {
            if (root.empty())
                return;
            auto x = root.at_path(section + ".position.x").value_or(0.0f);
            auto y = root.at_path(section + ".position.y").value_or(0.0f);
            _position = ImGuiMCP::ImVec2(x, y);
            _size = root.at_path(section + ".size").value_or(0.01f);
            auto alignment = root.at_path(section + ".horizontalAlignment").value_or(std::string{"left"});
            _horizontalAlignment = alignment == "center"  ? LayoutAlign::Center
                                   : alignment == "right" ? LayoutAlign::End
                                                          : LayoutAlign::Start;
        }

        void saveConfig(toml::table &root, const std::string &section)
        {
            if (!root.contains(section))
                root.insert(section, toml::table{});
            auto &sec = *root.get_as<toml::table>(section);
            if (!sec.contains("position"))
                sec.insert("position", toml::table{});
            auto &pos = *sec.get_as<toml::table>("position");
            pos.insert_or_assign("x", _position.x);
            pos.insert_or_assign("y", _position.y);
            sec.insert_or_assign("size", _size);
            constexpr const char *names[]{"left", "center", "right"};
            sec.insert_or_assign("horizontalAlignment", names[static_cast<int>(_horizontalAlignment)]);
        }

        void showConfigMarker() { _configActive = true; }

        bool renderPlacementConfig()
        {
            bool changed = ConfigUi::percent("From left", &_position.x, 0.1f, 0.0f, 100.0f);
            changed |= ConfigUi::percent("From top", &_position.y, 0.1f, 0.0f, 100.0f);
            return changed;
        }

        bool renderSizeConfig(float scale, bool showAlignment)
        {
            bool changed = ConfigUi::drawnPercent("Size", &_size, scale, 0.05f, 0.0f, 100.0f);
            if (!showAlignment)
                return changed;

            int alignmentIndex = static_cast<int>(_horizontalAlignment);
            if (ConfigUi::choice("Align text", alignmentIndex, {"Left", "Center", "Right"}))
            {
                _horizontalAlignment = static_cast<LayoutAlign>(alignmentIndex);
                changed = true;
            }

            return changed;
        }

        void renderConfigOverlay()
        {
            if (!_configActive)
                return;
            _configActive = false;

            auto pos = normalizedPosition();
            const float tickLength = std::max(normalizedSize(), 12.0f);
            const float tickStart = pos.x - tickLength * WidgetGeometry::anchorFactor(_horizontalAlignment);

            constexpr unsigned int markerColor = IM_COL32(255, 255, 0, 255);
            D3DRenderer::AddCircleFilled(pos.x, pos.y, 4.0f, markerColor);

            D3DRenderer::AddLine(tickStart, pos.y, tickStart + tickLength, pos.y, markerColor, 2.0f);
        }

        ImGuiMCP::ImVec2 normalizedPosition() const
        {
            return ImGuiMCP::ImVec2(DrawUtils::normalizeX(_effectivePosition.x), DrawUtils::normalizeY(_effectivePosition.y));
        }

        float normalizedSize() const { return DrawUtils::normalizeY(_effectiveSize); }
        float effectiveSize() const { return _effectiveSize; }

        void applyGroupModifiers(const GroupModifiers &mods)
        {
            _effectivePosition = mods.position.value_or(_position);
            _effectiveSize = _size * mods.sizeScale;
            _laidOut = mods.position.has_value();
            _laidOutWidth = mods.laidOutWidth;
            _effectiveAlignment = mods.textAlign.value_or(_horizontalAlignment);
        }

        bool isLaidOut() const { return _laidOut; }

        float alignedLeft(float textWidth) const
        {
            const float slack = _laidOut ? std::max(0.0f, _laidOutWidth - textWidth) : -textWidth;
            return normalizedPosition().x + slack * WidgetGeometry::anchorFactor(_effectiveAlignment);
        }

        void bakeLayout()
        {
            _horizontalAlignment = _effectiveAlignment;
            const float screenWidth = D3DRenderer::GetDisplayWidth();
            if (_laidOut && screenWidth > 0.0f)
            {
                const LayoutRect slot{_effectivePosition.x, _effectivePosition.y, _laidOutWidth / screenWidth, 0.0f};
                const auto anchor = WidgetGeometry::anchorPointOf(slot, _horizontalAlignment, LayoutAlign::Start);
                _position = ImGuiMCP::ImVec2(anchor.x, anchor.y);
            }
            _size = _effectiveSize;
        }

    protected:
        ImGuiMCP::ImVec2 _position{0.1f, 0.1f};
        float _size{0.1f};
        LayoutAlign _horizontalAlignment{LayoutAlign::Start};

    private:
        ImGuiMCP::ImVec2 _effectivePosition{0.1f, 0.1f};
        float _effectiveSize{0.1f};
        LayoutAlign _effectiveAlignment{LayoutAlign::Start};
        bool _laidOut{false};
        float _laidOutWidth{0.0f};
        bool _configActive{false};
    };

    class ColoredMixin
    {
    public:
        void configure(const toml::table &root, const std::string &section)
        {
            if (root.empty())
                return;
            _color = ColorConfig::loadColorFromConfig(root.at_path(section + ".color"), _color);
        }

        void saveConfig(toml::table &root, const std::string &section)
        {
            if (!root.contains(section))
                root.insert(section, toml::table{});
            auto &sec = *root.get_as<toml::table>(section);
            if (!sec.contains("color"))
                sec.insert("color", toml::table{});
            ColorConfig::saveColorToConfig(_color, *sec.get_as<toml::table>("color"));
            for (const char *retired : {"outlineColor", "outlineSize", "shadowColor"})
                sec.erase(retired);
        }

        bool renderColorConfig(ConfigContext &context, const char *name)
        {
            if (const auto *source = context.inherited.color)
            {
                ConfigUi::setByContainer(std::string(name) + " is set by " + source->name + ".", *source, context);
                return false;
            }
            return ConfigUi::color(name, &_color.x);
        }

        unsigned int color() const { return DrawUtils::rgbaToColor(_valueColor.value_or(_effectiveColor)); }
        void applyGroupModifiers(const GroupModifiers &mods)
        {
            _effectiveColor = mods.color.value_or(_color);
        }

    protected:
        ImGuiMCP::ImVec4 _color{1.0f, 1.0f, 1.0f, 1.0f};
        std::optional<ImGuiMCP::ImVec4> _valueColor{std::nullopt};

    private:
        ImGuiMCP::ImVec4 _effectiveColor{1.0f, 1.0f, 1.0f, 1.0f};
    };

}