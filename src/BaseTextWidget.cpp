#include "BaseTextWidget.h"
#include "WidgetLayout.h"

#include <cfloat>
#include <cmath>
#include <format>

#include "IconCatalog.h"
#include "OutlineStyle.h"

namespace InfoWidgets
{
    bool BaseTextWidget::renderConfig(ConfigContext &context)
    {
        RectMixin::showConfigMarker();

        ConfigUi::section("Visibility");
        bool changed = PollingMixin::renderConfig();
        changed |= renderVisibilityConfig();

        ConfigUi::section("Placement");
        if (const auto *flow = context.inherited.positionedBy)
        {
            ConfigUi::setByContainer(std::string("Placed by the ") + std::string(ContainerData::layoutName(flow->layout)) +
                                         " it is in. Change its order there.",
                                     *flow, context);
        }
        else
        {
            changed |= RectMixin::renderPlacementConfig();
            if (context.parent)
                ConfigUi::hint("Relative to the other items in " + context.parent->name + ".");
        }

        ConfigUi::section("Appearance");
        changed |= RectMixin::renderSizeConfig(context.inherited.scale,
                                               !context.parent ||
                                                   (context.parent->steadyWidth && !isIcon() && !context.inherited.table));
        if (const auto *table = context.inherited.table; table && !isIcon())
            ConfigUi::setByContainer("Text alignment is set by " + table->name + ".", *table, context);
        if (hasConfigurableColor())
            changed |= ColoredMixin::renderColorConfig(context, hasStatusColors() ? "Normal color" : "Color");
        changed |= renderAppearanceConfig();

        if (hasSharedConfig())
        {
            ConfigUi::section(_partner ? ("Shared with " + _partner->displayName()).c_str() : "Status");
            if (renderSharedConfig())
            {
                changed = true;
                shareWithPartner();
            }
        }
        return changed;
    }

    void BaseTextWidget::shareWithPartner()
    {
        if (!_partner || !hasSharedConfig())
            return;
        toml::table shared{{"shared", toml::table{}}};
        saveShared(shared, "shared");
        _partner->loadShared(shared, "shared");
    }

    bool IconWidget::renderIconPicker()
    {
        bool changed = false;

        const char *currentName = "(Custom)";
        for (const auto &entry : IconCatalog::kEntries)
        {
            if (_icon == entry.glyph)
            {
                currentName = entry.name;
                break;
            }
        }

        ConfigUi::label("Icon");
        if (ImGuiMCP::ImGui::BeginCombo("##icon", currentName, ImGuiMCP::ImGuiComboFlags_HeightLargest))
        {
            ImGuiMCP::ImGui::SetNextItemWidth(-1.0f);
            ImGuiMCP::ImGui::InputTextWithHint("##IconFilter", "Search icons...", _iconFilter, sizeof(_iconFilter));
            ImGuiMCP::ImGui::Separator();

            for (const auto &entry : IconCatalog::kEntries)
            {
                if (_iconFilter[0] != '\0' &&
                    !ImGuiMCP::ImGui::ImStristr(entry.name, nullptr, _iconFilter, nullptr))
                    continue;

                bool isSelected = (_icon == entry.glyph);
                if (ImGuiMCP::ImGui::Selectable(entry.name, isSelected))
                {
                    _icon = entry.glyph;
                    _text = _icon;
                    changed = true;
                }
                if (isSelected)
                    ImGuiMCP::ImGui::SetItemDefaultFocus();
            }
            ImGuiMCP::ImGui::EndCombo();
        }

        if (!_defaultIcon.empty() && _icon != _defaultIcon)
        {
            ImGuiMCP::ImGui::SameLine();
            if (ImGuiMCP::ImGui::Button("Reset"))
            {
                _icon = _defaultIcon;
                _text = _icon;
                changed = true;
            }
        }

        return changed;
    }

    void BaseTextWidget::updateAndRender(float deltaTime)
    {
        if (!PollingMixin::shouldRun())
        {
            if (_wasEnabled)
            {
                _wasEnabled = false;
                disable();
                if (isLaidOut())
                    WidgetLayout::markDirty();
            }
            return;
        }
        const bool wasShowing = _wasEnabled && !_text.empty();
        if (PollingMixin::tick(deltaTime, pollingIntervalSeconds()))
        {
            update();
            if (isLaidOut() && _text != _layoutText)
            {
                _layoutText = _text;
                WidgetLayout::markDirty();
            }
        }
        _wasEnabled = true;
        if (isLaidOut() && !wasShowing && !_text.empty())
        {
            WidgetLayout::markDirty();
            return;
        }
        render();
    }

    void BaseTextWidget::render()
    {
        ImFont *f = font();
        if (!f)
            return;

        auto pos = normalizedPosition();
        pos.y = std::round(pos.y);
        float size = normalizedSize();

        if (!_text.empty())
            pos.x = alignedLeft(f->CalcTextSizeA(size, FLT_MAX, 0.0f, _text.c_str()).x);

        const auto &outline = outlineStyle();
        if (outline.color[3] > 0.0f && outline.size > 0)
        {
            const unsigned int oc = DrawUtils::rgbaToColor(
                ImGuiMCP::ImVec4(outline.color[0], outline.color[1], outline.color[2], outline.color[3]));
            const int os = outline.size;
            for (int dx = -os; dx <= os; ++dx)
                for (int dy = -os; dy <= os; ++dy)
                    if (dx != 0 || dy != 0)
                        D3DRenderer::AddText(pos.x + dx, pos.y + dy, size, oc, f, _text.c_str());
        }

        D3DRenderer::AddText(pos.x, pos.y, size, color(), f, _text.c_str());
    }
}
