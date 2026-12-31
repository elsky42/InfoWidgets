#pragma once

#include "PairedWidget.h"

namespace InfoWidgets
{
    class ShoutCooldownMixin
    {
    protected:
        float remainingShoutCooldown() const;
        void applyCooldownColor(std::optional<ImGuiMCP::ImVec4> &valueColor, float remaining);
        void loadSettings(const toml::table &root, const std::string &section);
        void saveSettings(toml::table &root, const std::string &section);
        bool renderSettings();

        bool hideWhenReady() const { return _hideWhenReady; }

        bool requireShoutSelected() const { return _requireShoutSelected; }
        bool isShoutSelected() const;

        ImGuiMCP::ImVec4 _highCooldownColor{0.9f, 0.1f, 0.1f, 1.0f};
        ImGuiMCP::ImVec4 _mediumCooldownColor{1.0f, 0.85f, 0.0f, 1.0f};
        ImGuiMCP::ImVec4 _lowCooldownColor{1.0f, 0.95f, 0.6f, 1.0f};

    private:
        bool _hideWhenReady{false};
        bool _requireShoutSelected{true};
    };

    class ShoutCooldownTextWidget final : public PairedWidget<TextWidget, ShoutCooldownMixin>
    {
    public:
        std::string layoutSample() const override { return "000"; }
        std::string widgetConfigName() override;
        void update() override;

    protected:
        float pollingIntervalSeconds() const override { return 0.2f; }
    };

    class ShoutCooldownIconWidget final : public PairedWidget<IconWidget, ShoutCooldownMixin>
    {
    public:
        ShoutCooldownIconWidget();
        std::string widgetConfigName() override;
        void update() override;

    protected:
        float pollingIntervalSeconds() const override { return 0.2f; }
    };
}
