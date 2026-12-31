#include "WidgetLayoutInternal.h"

#include <algorithm>
#include <cstdio>
#include <functional>
#include <optional>
#include <unordered_set>
#include <utility>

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

        constexpr auto kExportFolder = "Data/SKSE/Plugins/InfoWidgets/Exports";

        enum AddTab
        {
            kWidgetsTab,
            kContainersTab,
            kImportTab
        };

        struct Dialog
        {
            std::string title;
            std::string text;
            std::vector<std::pair<std::string, std::string>> items;
            std::string after;
            const char *accept{nullptr};
            bool changesHud{false};
            std::function<void()> onAccept;
            std::function<void()> onCancel;
            std::function<void(Dialog &)> input;
        };

        ContainerChild s_selected;
        bool s_adding{false};
        std::string s_addTarget;
        int s_addTab{kWidgetsTab};
        std::vector<ContainerExport::File> s_exports;
        std::optional<Dialog> s_dialog;
        bool s_openDialog{false};
        std::string s_message;
        bool s_reveal{false};
        char s_filter[64]{};
        char s_addFilter[64]{};
        char s_nameBuffer[64]{};
        char s_exportName[64]{};
        std::unordered_set<std::string> s_collapsed;
        std::function<void()> s_pending;

        bool isSelected(const ContainerChild &item)
        {
            return s_adding ? item.isContainer && !item.id.empty() && item.id == s_addTarget : s_selected == item;
        }

        const ContainerChild kOutside{true, {}};

        bool outsideSelected() { return s_selected.isContainer && s_selected.id.empty(); }

        void select(const ContainerChild &item)
        {
            s_selected = item;
            s_adding = false;
            s_reveal = true;
        }

        void openAddPane(const std::string &targetId)
        {
            s_adding = true;
            s_addTarget = targetId;
            s_addTab = kWidgetsTab;
            s_addFilter[0] = '\0';
        }

        void ask(Dialog dialog)
        {
            s_dialog = std::move(dialog);
            s_openDialog = true;
        }

        const Container *selectionParent()
        {
            return s_selected.id.empty() ? nullptr
                                         : Tree::parentOf(containers(), s_selected.id, s_selected.isContainer);
        }

        void dropStaleSelection()
        {
            if (!s_addTarget.empty() && !Tree::find(containers(), s_addTarget))
            {
                s_adding = false;
                s_addTarget.clear();
            }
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
                openAddPane({});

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

        std::string placeOf(const ContainerChild &item)
        {
            if (const auto *parent = Tree::parentOf(containers(), item.id, item.isContainer))
                return !s_addTarget.empty() && parent->id == s_addTarget ? "already here" : "in " + parent->name;
            return !item.isContainer && isOnHud(item.id) ? "outside containers" : "";
        }

        void queueAdd(std::function<void(const std::string &)> add)
        {
            s_pending = [add = std::move(add), target = s_addTarget] {
                add(target);
                s_collapsed.erase(target);
            };
        }

        bool renderAddWidget(const char *kind, const std::string &id)
        {
            const bool onHud = isOnHud(id);
            if (!Gui::Button((onHud ? std::string("Move ") + (kind[0] == 'I' ? "icon" : "text") : kind).c_str()))
                return false;
            queueAdd([id, onHud](const std::string &target) {
                if (onHud)
                    moveItem({false, id}, target);
                else
                    addWidget(id, target);
            });
            return true;
        }

        bool renderAddWidgets()
        {
            std::vector<WidgetCatalog::Entry> entries;
            for (auto *widget : widgetsByDisplayName())
                entries.push_back({widget->widgetConfigName(), widget->displayName(), widget->isIcon()});

            const auto canAdd = [](const std::string &id) {
                if (id.empty())
                    return false;
                if (s_addTarget.empty())
                    return !isOnHud(id);
                const auto *parent = Tree::parentOf(containers(), id, false);
                return !parent || parent->id != s_addTarget;
            };

            bool changed = false;
            bool found = false;
            for (const auto &stat : WidgetCatalog::groupByStat(entries))
            {
                if (!WidgetCatalog::matches(stat.name, s_addFilter))
                    continue;
                found = true;

                const bool icon = canAdd(stat.iconId);
                const bool text = canAdd(stat.textId);
                Gui::PushID(stat.name.c_str());
                ConfigUi::label(stat.name.c_str());
                const float lineStart = Gui::GetCursorPosX();
                if (icon && text && !isOnHud(stat.iconId) && !isOnHud(stat.textId))
                {
                    if (Gui::Button("Icon + text"))
                    {
                        queueAdd([stat](const std::string &target) {
                            const std::string id = addContainer(target);
                            Tree::find(containers(), id)->name = stat.name;
                            addWidget(stat.iconId, id);
                            addWidget(stat.textId, id);
                        });
                        changed = true;
                    }
                    ConfigUi::continueLine("Icon", lineStart);
                }
                if (icon)
                    changed |= renderAddWidget("Icon", stat.iconId);
                if (icon && text)
                    ConfigUi::continueLine("Move text", lineStart);
                if (text)
                    changed |= renderAddWidget("Text", stat.textId);

                const std::string note =
                    WidgetCatalog::placeNote(stat, placeOf({false, stat.iconId}), placeOf({false, stat.textId}));
                if (!note.empty())
                {
                    if (icon || text)
                        ConfigUi::continueLine(note.c_str(), lineStart);
                    Gui::AlignTextToFramePadding();
                    ConfigUi::hint(note);
                }
                Gui::PopID();
            }
            if (!found)
                ConfigUi::hint("Nothing matches.");
            return changed;
        }

        bool renderAddContainers()
        {
            bool changed = false;
            if (Gui::Button("New container"))
            {
                queueAdd([](const std::string &target) { select({true, addContainer(target)}); });
                changed = true;
            }
            if (s_addTarget.empty())
                return changed;

            bool found = false;
            for (const auto &container : containers())
            {
                const auto *parent = Tree::parentOf(containers(), container.id, true);
                if ((parent && parent->id == s_addTarget) || Tree::wouldCycle(containers(), s_addTarget, container.id) ||
                    !WidgetCatalog::matches(container.name, s_addFilter))
                    continue;
                if (!found)
                    ConfigUi::section("Already on your HUD");
                found = true;

                Gui::PushID(container.id.c_str());
                ConfigUi::label(container.name.c_str());
                const float lineStart = Gui::GetCursorPosX();
                if (Gui::Button("Move here"))
                {
                    queueAdd([id = container.id](const std::string &target) { moveItem({true, id}, target); });
                    changed = true;
                }
                if (const std::string place = placeOf({true, container.id}); !place.empty())
                {
                    ConfigUi::continueLine(place.c_str(), lineStart);
                    Gui::AlignTextToFramePadding();
                    ConfigUi::hint(place);
                }
                Gui::PopID();
            }
            if (!found && s_addFilter[0] != '\0')
                ConfigUi::hint("Nothing matches.");
            return changed;
        }

        bool requestImport(const std::string &fileName, const ContainerExport::Bundle &bundle)
        {
            std::vector<std::pair<std::string, std::string>> unknown;
            std::vector<std::pair<std::string, std::string>> onHud;
            for (const auto &id : ContainerExport::widgetsIn(bundle))
            {
                if (!findWidget(id))
                    unknown.emplace_back(ContainerData::cleanName(id), "");
                else if (isOnHud(id))
                    onHud.emplace_back(displayNameOf(id), placeOf({false, id}));
            }

            if (!unknown.empty())
            {
                ask({"Could not import " + fileName,
                     unknown.size() == 1 ? "The file uses a widget that doesn't exist in this version of InfoWidgets:"
                                         : "The file uses widgets that don't exist in this version of InfoWidgets:",
                     std::move(unknown), "Nothing on your HUD was changed."});
                return false;
            }

            const auto import = [bundle, target = s_addTarget] {
                s_collapsed.erase(target);
                select({true, importContainer(bundle, target)});
            };
            if (onHud.empty())
            {
                s_pending = import;
                return true;
            }

            const std::string name = ContainerExport::nameOf(bundle).empty() ? fileName : ContainerExport::nameOf(bundle);
            const bool one = onHud.size() == 1;
            const std::string text = one ? "1 widget is already on your HUD:"
                                         : std::to_string(onHud.size()) + " widgets are already on your HUD:";
            ask({"Import " + fileName + "?", text, std::move(onHud),
                 one ? "It will move into " + name + " and take its settings from the file."
                     : "They will move into " + name + " and take their settings from the file.",
                 "Move and import", true, import});
            return false;
        }

        bool renderAddImports()
        {
            ConfigUi::hint(std::string("Files in ") + kExportFolder);
            if (s_exports.empty())
            {
                ConfigUi::hint("There are none yet. Select a container and use Export to make one.");
                return false;
            }

            bool changed = false;
            bool found = false;
            for (const auto &file : s_exports)
            {
                if (!WidgetCatalog::matches(file.name, s_addFilter))
                    continue;
                found = true;

                Gui::PushID(file.name.c_str());
                ConfigUi::label(file.name.c_str());
                if (file.bundle)
                {
                    if (Gui::Button("Import"))
                        changed |= requestImport(file.name, *file.bundle);
                    Gui::SameLine();
                }
                Gui::AlignTextToFramePadding();
                if (const auto count = file.bundle ? ContainerExport::widgetsIn(*file.bundle).size() : 0; !file.bundle)
                    ConfigUi::hint("This file can't be read.");
                else
                    ConfigUi::hint(count == 1 ? "1 widget" : std::to_string(count) + " widgets");
                Gui::PopID();
            }
            if (!found)
                ConfigUi::hint("Nothing matches.");
            return changed;
        }

        bool renderAddPane()
        {
            const auto *target = Tree::find(containers(), s_addTarget);
            Gui::AlignTextToFramePadding();
            Gui::TextUnformatted(target ? ("Add to " + target->name).c_str() : "Add to HUD");
            Gui::SameLine();
            ConfigUi::rightAligned(ConfigUi::buttonWidth("Done"));
            if (Gui::Button("Done"))
                s_adding = false;
            Gui::Separator();

            if (ConfigUi::segments(s_addTab, {"Widgets", "Containers", "Import"}))
            {
                s_addFilter[0] = '\0';
                if (s_addTab == kImportTab)
                    s_exports = ContainerExport::list(kExportFolder);
            }
            Gui::SameLine();
            Gui::SetNextItemWidth(-1.0f);
            Gui::InputTextWithHint("##addFilter", "Find", s_addFilter, sizeof(s_addFilter));

            bool changed = false;
            Gui::PushID(s_addTab);
            if (Gui::BeginChild("catalog"))
                changed = s_addTab == kWidgetsTab      ? renderAddWidgets()
                          : s_addTab == kContainersTab ? renderAddContainers()
                                                       : renderAddImports();
            Gui::EndChild();
            Gui::PopID();
            return changed;
        }

        bool renderDialog()
        {
            constexpr const char *id = "###dialog";
            if (s_openDialog)
                Gui::OpenPopup(id);
            s_openDialog = false;
            if (!s_dialog)
                return false;

            auto *viewport = Gui::GetMainViewport();
            Gui::SetNextWindowPos(ImGuiMCP::ImVec2(viewport->Pos.x + viewport->Size.x * 0.5f,
                                                   viewport->Pos.y + viewport->Size.y * 0.5f),
                                  ImGuiMCP::ImGuiCond_Appearing, ImGuiMCP::ImVec2(0.5f, 0.5f));
            if (!Gui::BeginPopupModal((s_dialog->title + id).c_str(), nullptr,
                                      ImGuiMCP::ImGuiWindowFlags_AlwaysAutoResize))
            {
                s_dialog.reset();
                return false;
            }

            Gui::TextUnformatted(s_dialog->text.c_str());
            if (s_dialog->input)
                s_dialog->input(*s_dialog);
            if (!s_dialog->items.empty())
            {
                const float font = Gui::GetFontSize();
                const float rows = static_cast<float>(std::min<std::size_t>(s_dialog->items.size(), 10)) + 0.5f;
                if (Gui::BeginChild("items", ImGuiMCP::ImVec2(font * 26.0f, rows * Gui::GetTextLineHeightWithSpacing())))
                    for (const auto &[name, place] : s_dialog->items)
                    {
                        Gui::TextUnformatted(name.c_str());
                        if (place.empty())
                            continue;
                        Gui::SameLine(font * 13.0f);
                        ConfigUi::hint(place, false);
                    }
                Gui::EndChild();
            }
            if (!s_dialog->after.empty())
                Gui::TextUnformatted(s_dialog->after.c_str());
            Gui::Separator();

            bool changed = false;
            bool close = false;
            if (s_dialog->accept)
            {
                if (Gui::Button(s_dialog->accept))
                {
                    s_pending = s_dialog->onAccept;
                    changed = s_dialog->changesHud;
                    close = true;
                }
                if (!s_dialog->input)
                    Gui::SetItemDefaultFocus();
                Gui::SameLine();
            }
            if (Gui::Button(s_dialog->accept ? "Cancel" : "OK"))
            {
                s_pending = s_dialog->onCancel;
                close = true;
            }
            if (close)
            {
                Gui::CloseCurrentPopup();
                s_dialog.reset();
            }
            Gui::EndPopup();
            return changed;
        }

        void writeExport(const std::string &id, const std::string &fileName)
        {
            const bool saved = ContainerExport::save(kExportFolder, fileName, exportContainer(id));
            if (saved)
                SKSE::log::info("Exported a container to {}/{}.toml", kExportFolder, fileName);
            else
                SKSE::log::error("Could not export to {}/{}.toml: the file can't be written, or something in the "
                                 "container is drawn taller than the screen",
                                 kExportFolder, fileName);
            s_message = saved ? "Exported to Exports/" + fileName + ".toml" : "Could not export, see the log";
        }

        void describeExport(Dialog &dialog)
        {
            dialog.after = "Saves to Exports/" + ContainerExport::fileNameFor(s_exportName) + ".toml";
        }

        void askExportName(const std::string &id)
        {
            Dialog dialog{"Export " + nameOf({true, id}), "File name"};
            dialog.accept = "Export";
            dialog.onAccept = [id] {
                const std::string fileName = ContainerExport::fileNameFor(s_exportName);
                if (!ContainerExport::exists(kExportFolder, fileName))
                {
                    writeExport(id, fileName);
                    return;
                }
                Dialog replace{"Replace " + fileName + ".toml?",
                               "You already have an export with this name. Replacing it can't be undone."};
                replace.accept = "Replace";
                replace.onAccept = [id, fileName] { writeExport(id, fileName); };
                replace.onCancel = [id] { askExportName(id); };
                ask(std::move(replace));
            };
            dialog.input = [](Dialog &shown) {
                if (Gui::IsWindowAppearing())
                    Gui::SetKeyboardFocusHere();
                Gui::SetNextItemWidth(Gui::GetFontSize() * 26.0f);
                if (Gui::InputText("##exportName", s_exportName, sizeof(s_exportName)))
                    describeExport(shown);
            };
            describeExport(dialog);
            ask(std::move(dialog));
        }

        void requestExport(const Container &container)
        {
            std::snprintf(s_exportName, sizeof(s_exportName), "%s", container.name.c_str());
            askExportName(container.id);
        }

        void selectParent()
        {
            const auto *parent = selectionParent();
            select(parent ? ContainerChild{true, parent->id} : ContainerChild{});
        }

        void requestUngroup(const Container &container)
        {
            const int shifted = Tree::siblingsShiftedByUngroup(containers(), container.id);
            ask({"Ungroup " + container.name + "?",
                 "Its contents move outside containers and stay where they are drawn.", {},
                 shifted > 0 ? "The other " + std::to_string(shifted) + " item(s) next to it will close the space it leaves."
                             : "",
                 "Ungroup", true, [id = container.id] {
                     selectParent();
                     ungroupContainer(id);
                 }});
        }

        bool renderHeader(Container *container)
        {
            bool changed = false;
            if (!container)
            {
                Gui::AlignTextToFramePadding();
                Gui::TextUnformatted(displayNameOf(s_selected.id).c_str());
            }
            else
            {
                std::snprintf(s_nameBuffer, sizeof(s_nameBuffer), "%s", container->name.c_str());
                const float buttons = ConfigUi::buttonWidth("Export") + ConfigUi::buttonWidth("Ungroup") +
                                      2.0f * Gui::GetStyle()->ItemSpacing.x;
                Gui::SetNextItemWidth(-buttons);
                if (Gui::InputTextWithHint("##name", "Name", s_nameBuffer, sizeof(s_nameBuffer)))
                {
                    container->name = s_nameBuffer;
                    changed = true;
                }
                Gui::SameLine();
                if (Gui::Button("Export"))
                    requestExport(*container);
                if (Gui::IsItemHovered())
                    Gui::SetTooltip("Save this container and everything in it to a file you can import or share.");
                Gui::SameLine();
                if (Gui::Button("Ungroup"))
                    requestUngroup(*container);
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

        bool renderArrangement(Container &container, ConfigContext &context)
        {
            ConfigUi::section("Arrangement");

            bool changed = false;
            int layout = static_cast<int>(container.layout);
            if (ConfigUi::choice("Arrange as", layout, {"Free", "Row", "Column", "Table"}))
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
            else if (container.layout == LayoutMode::Table)
            {
                const float scale = Tree::scaleOf(containers(), container);
                ConfigUi::hint("Each row container inside is a line of the table, and its items line up in columns.");
                changed |= ConfigUi::drawnPercent("Row gap", &container.gap, scale, 0.05f, 0.0f, 100.0f);
                changed |= ConfigUi::drawnPercent("Column gap", &container.columnGap, scale, 0.05f, 0.0f, 100.0f);
                int align = static_cast<int>(container.align);
                if (ConfigUi::choice("Align text", align, {"Left", "Center", "Right"}))
                {
                    container.align = static_cast<LayoutAlign>(align);
                    changed = true;
                }
            }
            else
            {
                const auto *table = Tree::tableOf(containers(), container);
                if (table)
                    ConfigUi::setByContainer("The gap is set by " + table->name + ".", *table, context);
                else
                    changed |= ConfigUi::drawnPercent("Gap", &container.gap, Tree::scaleOf(containers(), container), 0.05f,
                                                  0.0f, 100.0f);
                if (!table && std::any_of(container.children.begin(), container.children.end(),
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
            const bool changed = renderMembers(container);
            if (Gui::Button("Add"))
                openAddPane(container.id);
            return changed;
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
                    changed |= renderArrangement(*container, context);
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

    std::string takeMessage() { return std::exchange(s_message, {}); }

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
        changed |= renderDialog();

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
