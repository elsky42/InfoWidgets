#include "WidgetLayoutInternal.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <unordered_set>

#include "ConfigUi.h"
#include "WidgetCatalog.h"

namespace InfoWidgets::WidgetLayout
{
    namespace
    {
        using namespace detail;
        namespace Tree = ContainerTree;
        namespace Gui = ImGuiMCP::ImGui;

        constexpr ImGuiMCP::ImVec4 kWarningColor{1.0f, 0.77f, 0.54f, 1.0f};

        ContainerChild s_selected;
        bool s_adding{false};
        bool s_reveal{false};
        char s_filter[64]{};
        char s_memberFilter[64]{};
        char s_nameBuffer[64]{};
        std::unordered_set<std::string> s_collapsed;
        std::function<void()> s_pending;

        bool isSelected(const ContainerChild &item)
        {
            return !s_adding && s_selected == item;
        }

        const ContainerChild kOutside{true, {}};

        bool outsideSelected() { return s_selected.isContainer && s_selected.id.empty(); }

        void select(const ContainerChild &item)
        {
            s_selected = item;
            s_adding = false;
            s_reveal = true;
        }

        const Container *selectionParent()
        {
            return s_selected.id.empty() ? nullptr
                                         : Tree::parentOf(containers(), s_selected.id, s_selected.isContainer);
        }

        void dropStaleSelection()
        {
            if (outsideSelected())
                return;
            const bool alive = s_selected.isContainer ? Tree::find(containers(), s_selected.id) != nullptr
                                                      : findWidget(s_selected.id) && isOnHud(s_selected.id);
            if (!alive)
                s_selected = {};
        }

        std::string nameOf(const ContainerChild &item)
        {
            if (!item.isContainer)
                return displayNameOf(item.id);
            const auto *container = Tree::find(containers(), item.id);
            return container ? container->name : item.id;
        }

        bool renderRow(const ContainerChild &item, int depth, const std::unordered_set<std::string> &offScreen)
        {
            bool changed = false;
            std::string info;

            Gui::PushID(item.isContainer ? "container" : "widget");
            Gui::PushID(item.id.c_str());
            Gui::SetCursorPosX(Gui::GetCursorPosX() + static_cast<float>(depth) * Gui::GetFontSize());

            bool dimmed = false;
            bool warn = false;
            if (item.isContainer)
            {
                const bool collapsed = s_collapsed.contains(item.id);
                Gui::BeginDisabled(s_filter[0] != '\0');
                if (Gui::ArrowButton("toggle", collapsed ? ImGuiMCP::ImGuiDir_Right : ImGuiMCP::ImGuiDir_Down))
                {
                    if (collapsed)
                        s_collapsed.erase(item.id);
                    else
                        s_collapsed.insert(item.id);
                }
                Gui::EndDisabled();
                warn = offScreen.contains(item.id);
                if (warn)
                    info = "off screen";
            }
            else if (auto *widget = findWidget(item.id))
            {
                bool enabled = widget->isEnabled();
                if (Gui::Checkbox("##enabled", &enabled))
                {
                    widget->setEnabled(enabled);
                    changed = true;
                }
                dimmed = !enabled;
                if (widget->isOnlyInCombat())
                    info = "combat";
            }

            Gui::SameLine();
            Gui::AlignTextToFramePadding();

            auto text = Gui::GetStyle()->Colors[ImGuiMCP::ImGuiCol_Text];
            if (dimmed)
                text.w *= 0.6f;
            Gui::PushStyleColor(ImGuiMCP::ImGuiCol_Text, text);
            const std::string label = nameOf(item) + "###row";
            if (Gui::Selectable(label.c_str(), isSelected(item), ImGuiMCP::ImGuiSelectableFlags_AllowOverlap))
            {
                if (s_filter[0] != '\0')
                {
                    s_pending = [item] {
                        s_filter[0] = '\0';
                        select(item);
                    };
                }
                else
                {
                    select(item);
                    s_reveal = false;
                }
            }
            Gui::PopStyleColor();

            if (s_reveal && isSelected(item))
            {
                Gui::SetScrollHereY();
                s_reveal = false;
            }

            if (!info.empty())
            {
                Gui::SameLine(0.0f, 0.0f);
                ImGuiMCP::ImVec2 size;
                Gui::CalcTextSize(&size, info.c_str(), nullptr, false, -1.0f);
                ImGuiMCP::ImVec2 region;
                Gui::GetContentRegionMax(&region);
                Gui::SetCursorPosX(region.x - size.x);
                if (warn)
                    Gui::TextColored(kWarningColor, "%s", info.c_str());
                else
                    ConfigUi::hint(info, false);
            }

            Gui::PopID();
            Gui::PopID();
            return changed;
        }

        bool renderBranch(const ContainerChild &item, int depth, const std::unordered_set<std::string> &offScreen)
        {
            if (item.isContainer && s_reveal)
                if (const auto *parent = selectionParent(); parent && Tree::wouldCycle(containers(), parent->id, item.id))
                    s_collapsed.erase(item.id);

            bool changed = renderRow(item, depth, offScreen);
            if (!item.isContainer || s_collapsed.contains(item.id))
                return changed;

            for (const auto &child : Tree::find(containers(), item.id)->children)
                changed |= renderBranch(child, depth + 1, offScreen);
            return changed;
        }

        bool renderMatches(const std::unordered_set<std::string> &offScreen)
        {
            bool changed = false;
            bool found = false;
            const auto tryRow = [&](const ContainerChild &item) {
                if (!WidgetCatalog::matches(nameOf(item), s_filter))
                    return;
                found = true;
                changed |= renderRow(item, 0, offScreen);
            };

            for (const auto &container : containers())
                tryRow({true, container.id});
            for (auto *widget : widgetsByDisplayName())
                if (const std::string name = widget->widgetConfigName(); isOnHud(name))
                    tryRow({false, name});

            if (!found)
                ConfigUi::hint("Nothing on your HUD matches.");
            return changed;
        }

        void renderCollapseAll()
        {
            const bool anyOpen = std::any_of(containers().begin(), containers().end(), [](const Container &container) {
                return !s_collapsed.contains(container.id);
            });

            Gui::BeginDisabled(containers().empty() || s_filter[0] != '\0');
            if (Gui::ArrowButton("collapseAll", anyOpen ? ImGuiMCP::ImGuiDir_Down : ImGuiMCP::ImGuiDir_Right))
            {
                s_collapsed.clear();
                if (anyOpen)
                    for (const auto &container : containers())
                        s_collapsed.insert(container.id);
            }
            Gui::EndDisabled();
            if (Gui::IsItemHovered())
                Gui::SetTooltip("%s", anyOpen ? "Collapse all containers" : "Expand all containers");
        }

        bool renderTree()
        {
            const float buttons = Gui::GetFrameHeight() + ConfigUi::buttonWidth("Add") +
                                  2.0f * Gui::GetStyle()->ItemSpacing.x;
            Gui::SetNextItemWidth(-buttons);
            Gui::InputTextWithHint("##find", "Find", s_filter, sizeof(s_filter));
            Gui::SameLine();
            renderCollapseAll();
            Gui::SameLine();
            if (Gui::Button("Add"))
                s_adding = true;

            bool changed = false;
            if (Gui::BeginChild("items"))
            {
                const auto offScreen = containersWithOffScreenContent();
                if (s_filter[0] != '\0')
                {
                    changed |= renderMatches(offScreen);
                }
                else
                {
                    for (const auto &container : containers())
                        if (Tree::isTopLevel(containers(), container))
                            changed |= renderBranch({true, container.id}, 0, offScreen);

                    const auto outside = outsideWidgets();
                    if (!outside.empty())
                    {
                        Gui::Separator();
                        Gui::AlignTextToFramePadding();
                        if (Gui::Selectable("Outside containers", isSelected(kOutside)))
                            select(kOutside);
                    }
                    for (const auto &name : outside)
                        changed |= renderRow({false, name}, 1, offScreen);

                    if (containers().empty() && outside.empty())
                        ConfigUi::hint("Your HUD is empty. Use Add to put something on it.");
                }
            }
            Gui::EndChild();
            return changed;
        }

        bool renderAddPane()
        {
            const auto *selected = s_selected.isContainer ? Tree::find(containers(), s_selected.id) : selectionParent();
            const std::string target = selected ? selected->id : std::string{};

            Gui::AlignTextToFramePadding();
            Gui::TextUnformatted(selected ? ("Add to " + selected->name).c_str() : "Add to HUD");
            Gui::SameLine();
            ConfigUi::rightAligned(ConfigUi::buttonWidth("Cancel"));
            if (Gui::Button("Cancel"))
                s_adding = false;
            Gui::Separator();

            bool changed = false;
            const auto queue = [&](std::function<ContainerChild()> create) {
                s_pending = [create = std::move(create)] { select(create()); };
                changed = true;
            };

            if (Gui::BeginChild("catalog"))
            {
                ConfigUi::label("Container");
                if (Gui::Button("New container"))
                    queue([target] { return ContainerChild{true, addContainer(target)}; });

                std::vector<WidgetCatalog::Entry> entries;
                for (auto *widget : widgetsByDisplayName())
                    entries.push_back({widget->widgetConfigName(), widget->displayName(), widget->isIcon()});

                for (const auto &stat : WidgetCatalog::groupByStat(entries))
                {
                    const bool icon = !stat.iconId.empty() && !isOnHud(stat.iconId);
                    const bool text = !stat.textId.empty() && !isOnHud(stat.textId);

                    Gui::PushID(stat.name.c_str());
                    ConfigUi::label(stat.name.c_str());
                    const float lineStart = Gui::GetCursorPosX();
                    if (icon && text)
                    {
                        if (Gui::Button("Icon + text"))
                            queue([stat, target] {
                                const std::string id = addContainer(target);
                                Tree::find(containers(), id)->name = stat.name;
                                addWidget(stat.iconId, id);
                                addWidget(stat.textId, id);
                                return ContainerChild{true, id};
                            });
                        ConfigUi::continueLine("Icon", lineStart);
                    }
                    if (icon && Gui::Button("Icon"))
                        queue([stat, target] {
                            addWidget(stat.iconId, target);
                            return ContainerChild{false, stat.iconId};
                        });
                    if (icon && text)
                        ConfigUi::continueLine("Text", lineStart);
                    if (text && Gui::Button("Text"))
                        queue([stat, target] {
                            addWidget(stat.textId, target);
                            return ContainerChild{false, stat.textId};
                        });
                    if (!icon && !text)
                    {
                        Gui::AlignTextToFramePadding();
                        ConfigUi::hint("Already on your HUD");
                    }
                    Gui::PopID();
                }
            }
            Gui::EndChild();
            return changed;
        }

        bool renderUngroupPopup(const Container &container)
        {
            auto *viewport = Gui::GetMainViewport();
            Gui::SetNextWindowPos(ImGuiMCP::ImVec2(viewport->Pos.x + viewport->Size.x * 0.5f,
                                                   viewport->Pos.y + viewport->Size.y * 0.5f),
                                  ImGuiMCP::ImGuiCond_Appearing, ImGuiMCP::ImVec2(0.5f, 0.5f));
            if (!Gui::BeginPopupModal("Ungroup?", nullptr, ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize))
                return false;

            bool confirmed = false;
            Gui::Text("Ungroup '%s'?", container.name.c_str());
            Gui::TextUnformatted("Its contents move outside containers and stay where they are drawn.");
            if (const int shifted = Tree::siblingsShiftedByUngroup(containers(), container.id); shifted > 0)
                Gui::Text("The other %d item(s) next to it will close the space it leaves.", shifted);
            Gui::Separator();
            if (Gui::Button("Ungroup"))
            {
                confirmed = true;
                Gui::CloseCurrentPopup();
            }
            Gui::SetItemDefaultFocus();
            Gui::SameLine();
            if (Gui::Button("Cancel"))
                Gui::CloseCurrentPopup();
            Gui::EndPopup();
            return confirmed;
        }

        void selectParent()
        {
            const auto *parent = selectionParent();
            select(parent ? ContainerChild{true, parent->id} : ContainerChild{});
        }

        bool renderHeader(Container *container)
        {
            const ContainerChild item = s_selected;
            bool changed = false;

            if (!container)
            {
                Gui::AlignTextToFramePadding();
                Gui::TextUnformatted(displayNameOf(item.id).c_str());
            }
            else
            {
                std::snprintf(s_nameBuffer, sizeof(s_nameBuffer), "%s", container->name.c_str());
                Gui::SetNextItemWidth(-(ConfigUi::buttonWidth("Ungroup") + Gui::GetStyle()->ItemSpacing.x));
                if (Gui::InputTextWithHint("##name", "Name", s_nameBuffer, sizeof(s_nameBuffer)))
                {
                    container->name = s_nameBuffer;
                    changed = true;
                }
                Gui::SameLine();
                if (Gui::Button("Ungroup"))
                    Gui::OpenPopup("Ungroup?");
                if (renderUngroupPopup(*container))
                {
                    s_pending = [item] {
                        selectParent();
                        ungroupContainer(item.id);
                    };
                    changed = true;
                }
            }

            return changed;
        }

        bool renderAnchor(Container &container)
        {
            static constexpr const char *vertical[]{"Top", "Middle", "Bottom"};
            static constexpr const char *horizontal[]{"left", "center", "right"};

            bool changed = false;
            const float font = Gui::GetFontSize();
            ConfigUi::label("Anchor");
            Gui::BeginGroup();
            Gui::PushStyleVar(ImGuiMCP::ImGuiStyleVar_ItemSpacing, ImGuiMCP::ImVec2(font * 0.1f, font * 0.1f));
            for (int cell = 0; cell < 9; ++cell)
            {
                const auto x = static_cast<LayoutAlign>(cell % 3);
                const auto y = static_cast<LayoutAlign>(cell / 3);
                const bool active = container.anchorX == x && container.anchorY == y;
                if (cell % 3 != 0)
                    Gui::SameLine();

                Gui::PushID(cell);
                if (active)
                    Gui::PushStyleColor(ImGuiMCP::ImGuiCol_Button, Gui::GetStyle()->Colors[ImGuiMCP::ImGuiCol_Text]);
                if (Gui::Button("##anchor", ImGuiMCP::ImVec2(font * 0.9f, font * 0.75f)))
                {
                    container.anchorX = x;
                    container.anchorY = y;
                    changed = true;
                }
                if (active)
                    Gui::PopStyleColor();
                Gui::PopID();
            }
            Gui::PopStyleVar();
            Gui::EndGroup();
            Gui::SameLine();
            Gui::Text("%s %s", vertical[static_cast<int>(container.anchorY)],
                      horizontal[static_cast<int>(container.anchorX)]);
            ConfigUi::hint("The point that stays in place when the contents change size.");
            return changed;
        }

        bool renderPlacement(Container &container, ConfigContext &context)
        {
            ConfigUi::section("Placement");
            const auto *parent = Tree::parentOf(containers(), container.id, true);
            if (parent && parent->layout != LayoutMode::None)
            {
                ConfigUi::setByContainer("Placed by the " + std::string(ContainerData::layoutName(parent->layout)) +
                                             " it is in. Change its order there.",
                                         *parent, context);
                return false;
            }

            bool changed = false;
            if (containersWithOffScreenContent().contains(container.id))
            {
                Gui::TextColored(kWarningColor, "Part of this container is off screen.");
                if (Gui::Button("Bring on screen"))
                {
                    bringOnScreen(container.id);
                    changed = true;
                }
            }

            changed |= ConfigUi::percent("From left", &container.position[0], 0.1f, -20.0f, 120.0f);
            changed |= ConfigUi::percent("From top", &container.position[1], 0.1f, -20.0f, 120.0f);
            changed |= renderAnchor(container);
            if (parent)
                ConfigUi::hint("Relative to the other items in " + parent->name + ".");
            return changed;
        }

        std::string widestTextsIn(const Container &container)
        {
            const float scale = Tree::scaleOf(containers(), container);
            std::vector<std::string> texts;
            for (const auto &child : container.children)
            {
                auto *widget = child.isContainer ? nullptr : findWidget(child.id);
                const float width = widget ? widget->layoutSampleWidth(widget->baseSize() * scale) : 0.0f;
                if (width <= 0.0f)
                    continue;
                char text[64];
                std::snprintf(text, sizeof(text), "%s, %.0f px", widget->layoutSample().c_str(), width);
                if (std::find(texts.begin(), texts.end(), text) == texts.end())
                    texts.push_back(text);
            }

            std::string joined;
            for (const auto &text : texts)
                joined += (joined.empty() ? "" : "; ") + text;
            return joined;
        }

        bool renderArrangement(Container &container)
        {
            ConfigUi::section("Arrangement");

            bool changed = false;
            int layout = static_cast<int>(container.layout);
            if (ConfigUi::choice("Arrange as", layout, {"Free", "Row", "Column"}))
            {
                if (static_cast<LayoutMode>(layout) == LayoutMode::None)
                    freezeContents(container.id);
                container.layout = static_cast<LayoutMode>(layout);
                changed = true;
            }

            if (container.layout == LayoutMode::None)
            {
                ConfigUi::hint("Each item keeps its own position inside this container.");
            }
            else
            {
                changed |= ConfigUi::drawnPercent("Gap", &container.gap, Tree::scaleOf(containers(), container), 0.05f,
                                                  0.0f, 100.0f);
                if (std::any_of(container.children.begin(), container.children.end(),
                                [](const ContainerChild &child) { return child.isContainer; }))
                {
                    if (Gui::Button("Copy gap to containers inside"))
                    {
                        Tree::copyGapInside(containers(), container.id);
                        changed = true;
                    }
                    if (Gui::IsItemHovered())
                        Gui::SetTooltip("Sets this gap on every container inside, at every level. "
                                        "You can still change each one afterwards.");
                }

                int align = static_cast<int>(container.align);
                const bool lined = container.layout == LayoutMode::Row
                                       ? ConfigUi::choice("Vertical alignment", align, {"Top", "Center", "Bottom"})
                                       : ConfigUi::choice("Horizontal alignment", align, {"Left", "Center", "Right"});
                if (lined)
                {
                    container.align = static_cast<LayoutAlign>(align);
                    changed = true;
                }
            }

            if (const std::string samples = widestTextsIn(container); !samples.empty())
            {
                changed |= ConfigUi::checkbox("Keep width steady", &container.steadyWidth);
                if (Gui::IsItemHovered())
                    Gui::SetTooltip("Each text keeps room for its longest usual value, "
                                    "so nothing shifts when it changes.");
                Gui::SameLine();
                ConfigUi::hint("(" + samples + ")");
            }
            return changed;
        }

        bool renderAppearance(Container &container)
        {
            ConfigUi::section("Applied to everything inside");

            ConfigUi::label("Scale");
            bool changed = Gui::DragFloat("##scale", &container.sizeScale, 0.01f, 0.05f, 5.0f, "%.2f x");

            changed |= ConfigUi::checkbox("Color", &container.overrideColor);
            if (Gui::IsItemHovered())
                Gui::SetTooltip("Replaces the color of each item. Status colors, such as a low charge, still show.");
            if (container.overrideColor)
            {
                Gui::SameLine();
                changed |= ConfigUi::swatch(container.color);
            }
            return changed;
        }

        bool renderMemberPicker(const std::string &targetId, const std::vector<ContainerChild> &candidates)
        {
            Gui::SetNextItemWidth(-1.0f);
            if (!Gui::BeginCombo("##addMember", "Add a widget or container", ImGuiMCP::ImGuiComboFlags_HeightLarge))
                return false;

            if (Gui::IsWindowAppearing())
            {
                s_memberFilter[0] = '\0';
                Gui::SetKeyboardFocusHere();
            }
            Gui::SetNextItemWidth(Gui::GetFontSize() * 16.0f);
            Gui::InputTextWithHint("##filter", "Find", s_memberFilter, sizeof(s_memberFilter));

            bool changed = false;
            bool found = false;
            const char *heading = nullptr;
            for (const auto &item : candidates)
            {
                const std::string name = nameOf(item);
                if (!WidgetCatalog::matches(name, s_memberFilter))
                    continue;
                found = true;

                if (const char *group = item.isContainer ? "Containers" : "Widgets"; group != heading)
                {
                    heading = group;
                    ConfigUi::section(heading);
                }

                const bool onHud = item.isContainer || isOnHud(item.id);
                Gui::PushID(item.isContainer ? "container" : "widget");
                Gui::PushID(item.id.c_str());
                if (Gui::Selectable((name + "###member").c_str(), false))
                {
                    s_pending = [item, targetId, onHud] {
                        if (onHud)
                            moveItem(item, targetId);
                        else
                            addWidget(item.id, targetId);
                        s_collapsed.erase(targetId);
                    };
                    changed = true;
                }
                if (const auto *parent = Tree::parentOf(containers(), item.id, item.isContainer))
                {
                    Gui::SameLine();
                    ConfigUi::hint("in " + parent->name, false);
                }
                else if (!onHud)
                {
                    Gui::SameLine();
                    ConfigUi::hint("not on HUD", false);
                }
                Gui::PopID();
                Gui::PopID();
            }
            if (!found)
                ConfigUi::hint("Nothing to add.", false);
            Gui::EndCombo();
            return changed;
        }

        void renderMemberName(const ContainerChild &item, float buttons)
        {
            ImGuiMCP::ImVec2 region;
            Gui::GetContentRegionAvail(&region);
            const float width = std::max(region.x - buttons, Gui::GetFontSize() * 4.0f);
            Gui::AlignTextToFramePadding();
            if (Gui::Selectable((nameOf(item) + "###member").c_str(), false, 0, ImGuiMCP::ImVec2(width, 0.0f)))
                s_pending = [item] { select(item); };
        }

        bool renderOutside()
        {
            Gui::AlignTextToFramePadding();
            Gui::TextUnformatted("Outside containers");
            Gui::Separator();

            bool changed = false;
            if (Gui::BeginChild("settings"))
            {
                const auto outside = outsideWidgets();
                ConfigUi::hint(outside.empty() ? "Every widget on your HUD is in a container."
                                               : "These widgets are on your HUD but not in a container.");
                const float buttons = ConfigUi::buttonWidth("Remove from HUD") + Gui::GetStyle()->ItemSpacing.x;
                for (const auto &name : outside)
                {
                    Gui::PushID(name.c_str());
                    renderMemberName({false, name}, buttons);
                    Gui::SameLine();
                    if (Gui::Button("Remove from HUD"))
                    {
                        s_pending = [name] { removeWidget(name); };
                        changed = true;
                    }
                    if (Gui::IsItemHovered())
                        Gui::SetTooltip("Its colors and other options are kept for when you add it back.");
                    Gui::PopID();
                }
            }
            Gui::EndChild();
            return changed;
        }

        bool renderMembers(const Container &container)
        {
            if (container.children.empty())
            {
                ConfigUi::hint("This container is empty.");
                return false;
            }

            bool changed = false;
            const float spacing = Gui::GetStyle()->ItemSpacing.x;
            const float buttons = 2.0f * Gui::GetFrameHeight() + ConfigUi::buttonWidth("Take out") + 3.0f * spacing;
            for (const auto &item : container.children)
            {
                Gui::PushID(item.isContainer ? "container" : "widget");
                Gui::PushID(item.id.c_str());

                renderMemberName(item, buttons);

                for (const int by : {-1, 1})
                {
                    Gui::SameLine();
                    Gui::BeginDisabled(!Tree::canShift(containers(), item, by));
                    if (Gui::ArrowButton(by < 0 ? "earlier" : "later",
                                         by < 0 ? ImGuiMCP::ImGuiDir_Up : ImGuiMCP::ImGuiDir_Down))
                    {
                        s_pending = [item, by] { Tree::shiftChild(containers(), item, by); };
                        changed = true;
                    }
                    Gui::EndDisabled();
                }

                Gui::SameLine();
                if (Gui::Button("Take out"))
                {
                    s_pending = [item] { moveItem(item, {}); };
                    changed = true;
                }
                if (Gui::IsItemHovered())
                    Gui::SetTooltip("Remove this %s from %s. It stays on your HUD, outside containers.",
                                    item.isContainer ? "container" : "widget", container.name.c_str());

                Gui::PopID();
                Gui::PopID();
            }
            return changed;
        }

        bool renderContents(const Container &container)
        {
            ConfigUi::section("Contents");
            bool changed = renderMembers(container);

            const auto isMember = [&](const ContainerChild &item) {
                return Tree::parentOf(containers(), item.id, item.isContainer) == &container;
            };

            std::vector<ContainerChild> candidates;
            for (const auto &candidate : containers())
                if (const ContainerChild item{true, candidate.id};
                    !isMember(item) && !Tree::wouldCycle(containers(), container.id, candidate.id))
                    candidates.push_back(item);
            for (auto *widget : widgetsByDisplayName())
                if (const ContainerChild item{false, widget->widgetConfigName()}; !isMember(item))
                    candidates.push_back(item);

            return renderMemberPicker(container.id, candidates) || changed;
        }

        bool renderInspector()
        {
            if (outsideSelected())
                return renderOutside();
            if (s_selected.id.empty())
            {
                ConfigUi::hint("Pick a container or widget from the list to change it, or use Add.");
                return false;
            }

            auto *container = s_selected.isContainer ? Tree::find(containers(), s_selected.id) : nullptr;
            auto *widget = s_selected.isContainer ? nullptr : findWidget(s_selected.id);

            bool changed = renderHeader(container);
            Gui::Separator();

            ConfigContext context;
            Gui::PushID(s_selected.id.c_str());
            if (Gui::BeginChild("settings"))
            {
                if (container)
                {
                    changed |= renderContents(*container);
                    changed |= renderPlacement(*container, context);
                    changed |= renderArrangement(*container);
                    changed |= renderAppearance(*container);
                }
                else if (widget)
                {
                    context.inherited = Tree::inheritedFor(containers(), s_selected.id);
                    context.parent = selectionParent();
                    changed |= widget->renderConfig(context);
                }
            }
            Gui::EndChild();
            Gui::PopID();

            if (!context.openContainer.empty())
                select({true, context.openContainer});
            return changed;
        }
    }

    const ContainerChild &detail::selection() { return s_selected; }

    bool renderConfig(float footerHeight)
    {
        markOverlayActive();
        dropStaleSelection();

        const char *outlines = "Outline containers on screen";
        ConfigUi::rightAligned(ConfigUi::buttonWidth(outlines) + Gui::GetFrameHeight());
        bool changed = Gui::Checkbox(outlines, &showBounds());

        ImGuiMCP::ImVec2 region;
        Gui::GetContentRegionAvail(&region);
        const float height = std::max(region.y - footerHeight, Gui::GetFontSize() * 6.0f);
        const float treeWidth = std::min(Gui::GetFontSize() * 18.0f, region.x * 0.42f);

        if (Gui::BeginChild("tree", ImGuiMCP::ImVec2(treeWidth, height), ImGuiMCP::ImGuiChildFlags_Border))
            changed |= renderTree();
        Gui::EndChild();

        Gui::SameLine();
        if (Gui::BeginChild("inspector", ImGuiMCP::ImVec2(0.0f, height), ImGuiMCP::ImGuiChildFlags_Border))
            changed |= s_adding ? renderAddPane() : renderInspector();
        Gui::EndChild();

        if (s_pending)
        {
            const auto pending = std::move(s_pending);
            s_pending = nullptr;
            pending();
        }

        markDirty();
        return changed;
    }
}
