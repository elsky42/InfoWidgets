#pragma once

#include "D3DRenderer.h"
#include "Widget.h"
#include "imgui_internal.h"

namespace InfoWidgets
{
    class BaseTextWidget : public Widget, public PollingMixin, public RectMixin, public ColoredMixin
    {
    public:
        virtual std::string widgetConfigName() = 0;
        virtual ImFont *font() = 0;

        void configure(const toml::table &root) override
        {
            if (root.empty())
                return;
            auto s = widgetConfigName();
            PollingMixin::configure(root, s);
            RectMixin::configure(root, s);
            ColoredMixin::configure(root, s);
        }

        void applyGroupModifiers(const GroupModifiers &mods) override
        {
            RectMixin::applyGroupModifiers(mods);
            ColoredMixin::applyGroupModifiers(mods);
        }

        ImGuiMCP::ImVec2 basePosition() const override { return _position; }
        void bakeLayout() override { RectMixin::bakeLayout(); }

        std::optional<LayoutRect> drawnRect() override
        {
            if (_text.empty())
                return std::nullopt;

            const auto metrics = measureForLayout(effectiveSize(), false);
            if (!metrics)
                return std::nullopt;

            return LayoutRect{alignedLeft(metrics->width), normalizedPosition().y + metrics->inkTop, metrics->width,
                              metrics->inkHeight};
        }
        float baseSize() const override { return _size; }

        float layoutSampleWidth(float atSize) override
        {
            ImFont *f = font();
            const std::string sample = layoutSample();
            if (!f || isIcon() || sample.empty())
                return 0.0f;
            return f->CalcTextSizeA(DrawUtils::normalizeY(atSize), FLT_MAX, 0.0f, sample.c_str()).x;
        }

        std::optional<WidgetMetrics> measureForLayout(float atSize, bool steadyWidth) override
        {
            ImFont *f = font();
            if (!f)
                return std::nullopt;

            const float pixelSize = DrawUtils::normalizeY(atSize);
            ImFontBaked *baked = f->GetFontBaked(pixelSize);
            if (!baked)
                return std::nullopt;

            const std::string drawn = measurementText();

            WidgetMetrics metrics;
            if (!drawn.empty())
                metrics.width = f->CalcTextSizeA(pixelSize, FLT_MAX, 0.0f, drawn.c_str()).x;
            if (drawn.empty() || steadyWidth)
                metrics.width = std::max(metrics.width, layoutSampleWidth(atSize));

            float top = 0.0f;
            float bottom = 0.0f;
            bool found = false;

            const std::string ink = isIcon() ? drawn : "1";
            for (const char *next = ink.c_str(); *next != '\0';)
            {
                unsigned int codepoint = 0;
                next += ImTextCharFromUtf8(&codepoint, next, nullptr);
                const ImFontGlyph *glyph = baked->FindGlyph(static_cast<ImWchar>(codepoint));
                if (!glyph || !glyph->Visible)
                    continue;

                top = found ? std::min(top, glyph->Y0) : glyph->Y0;
                bottom = found ? std::max(bottom, glyph->Y1) : glyph->Y1;
                found = true;
            }

            metrics.inkTop = found ? top : 0.0f;
            metrics.inkHeight = found ? bottom - top : pixelSize;
            return metrics;
        }

        bool isEnabled() const override { return _enabled; }
        void setEnabled(bool enabled) override { _enabled = enabled; }
        bool isOnlyInCombat() const override { return _onlyInCombat; }
        bool isShowing() const override { return !_text.empty() && PollingMixin::shouldRun(); }
        void setBaseSize(float size) override { _size = size; }
        void setBasePosition(const ImGuiMCP::ImVec2 &position) override { _position = position; }

        bool renderConfig(ConfigContext &context) override final;

        void setPartner(Widget *partner) override { _partner = partner; }
        Widget *partner() const override { return _partner; }
        void shareWithPartner() override;

        void saveConfig(toml::table &root) override
        {
            auto s = widgetConfigName();
            if (!root.contains(s))
                root.insert(s, toml::table{
                                   {"position", toml::table{}},
                                   {"color", toml::table{}}});
            PollingMixin::saveConfig(root, s);
            RectMixin::saveConfig(root, s);
            ColoredMixin::saveConfig(root, s);
        }

        void updateAndRender(float deltaTime) override final;
        void renderConfigOverlay() override { RectMixin::renderConfigOverlay(); }
        float widgetSize() const override { return normalizedSize(); }

    protected:
        virtual bool renderVisibilityConfig() { return false; }
        virtual bool renderAppearanceConfig() { return false; }
        virtual bool renderSharedConfig() { return false; }
        virtual bool hasSharedConfig() const { return false; }
        virtual bool hasStatusColors() const { return false; }
        virtual std::string measurementText() const { return _text; }
        virtual void update() = 0;
        virtual float pollingIntervalSeconds() const { return 1.0f; }
        virtual bool hasConfigurableColor() const { return true; }
        void render();

        std::string _text;
        std::string _layoutText;
        bool _wasEnabled{false};

    private:
        Widget *_partner{nullptr};
    };

    class IconWidget : public BaseTextWidget
    {
    public:
        ImFont *font() override { return D3DRenderer::IconFont(); }

        void configure(const toml::table &root) override
        {
            BaseTextWidget::configure(root);
            if (!hasConfigurableIcon())
                return;
            if (!root.empty())
                _icon = root.at_path(widgetConfigName() + ".icon").value_or(_icon);
            _text = _icon;
        }

        void saveConfig(toml::table &root) override
        {
            BaseTextWidget::saveConfig(root);
            if (hasConfigurableIcon())
                root.get_as<toml::table>(widgetConfigName())->insert_or_assign("icon", _icon);
        }

        bool renderAppearanceConfig() override { return hasConfigurableIcon() && renderIconPicker(); }

        void update() override { _text = _icon; }

        bool isIcon() const override { return true; }

    protected:
        std::string measurementText() const override { return _text.empty() ? _icon : _text; }
        virtual bool hasConfigurableIcon() const { return true; }
        std::string _icon;
        std::string _defaultIcon;

    private:
        char _iconFilter[64]{};
        bool renderIconPicker();
    };

    class TextWidget : public BaseTextWidget
    {
    public:
        ImFont *font() override { return D3DRenderer::TextFont(); }
    };
}
