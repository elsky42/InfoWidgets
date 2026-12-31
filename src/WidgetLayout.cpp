#include "WidgetLayoutInternal.h"

#include <algorithm>
#include <unordered_map>
#include <unordered_set>

#include "ContainerTree.h"
#include "D3DRenderer.h"
#include "LayoutEngine.h"
#include "WidgetGeometry.h"

namespace InfoWidgets::WidgetLayout
{
    using namespace detail;

    namespace
    {
        std::vector<Widget *> s_widgets;
        std::vector<Widget *> s_sortedWidgets;
        std::unordered_map<std::string, Widget *> s_byName;
        std::vector<Container> s_containers;
        std::unordered_set<std::string> s_outside;
        int s_nextId{1};
        bool s_dirty{true};

        LayoutEngine::Result s_layout;
        std::vector<std::string> s_offScreen;
        std::size_t s_reportedOffScreen{0};
        bool s_overlayActive{false};
        bool s_showBounds{true};

        bool hasScreen() { return D3DRenderer::GetDisplayWidth() > 0.0f && D3DRenderer::GetDisplayHeight() > 0.0f; }

        ImGuiMCP::ImVec2 toFraction(float x, float y)
        {
            return ImGuiMCP::ImVec2(x / D3DRenderer::GetDisplayWidth(), y / D3DRenderer::GetDisplayHeight());
        }

        std::optional<LayoutEngine::Leaf> leafFor(const std::string &name)
        {
            auto *widget = findWidget(name);
            if (!widget || !widget->isEnabled())
                return std::nullopt;

            const auto base = widget->basePosition();
            return LayoutEngine::Leaf{{base.x, base.y}, [widget](float scale, bool steadyWidth) {
                                          return widget->measureForLayout(widget->baseSize() * scale, steadyWidth);
                                      }, widget->isIcon(), widget->isShowing()};
        }

        void computeLayout(bool showHidden = false)
        {
            const float screenWidth = D3DRenderer::GetDisplayWidth();
            const float screenHeight = D3DRenderer::GetDisplayHeight();
            s_layout = LayoutEngine::compute(s_containers, screenWidth, screenHeight, [showHidden](const std::string &name) {
                auto leaf = leafFor(name);
                if (leaf && showHidden)
                    leaf->isShowing = true;
                return leaf;
            });
            if (s_layout.measureFailed)
                markDirty();

            s_offScreen.clear();
            for (const auto &[name, rect] : s_layout.widgets)
                if (rect.width > 0.0f && WidgetGeometry::isOffScreen(rect, screenWidth, screenHeight))
                    s_offScreen.push_back(name);
            if (s_offScreen.size() == s_reportedOffScreen)
                return;

            s_reportedOffScreen = s_offScreen.size();
            if (!s_offScreen.empty())
                SKSE::log::warn("{} widget(s) are off screen, one is {}", s_offScreen.size(), s_offScreen.front());
        }

        void recompose(bool showHidden = false)
        {
            if (hasScreen())
                computeLayout(showHidden);
            else
                markDirty();

            for (auto *widget : s_widgets)
            {
                const std::string name = widget->widgetConfigName();
                const auto inherited = ContainerTree::inheritedFor(s_containers, name);

                GroupModifiers mods;
                mods.sizeScale = inherited.scale;
                if (const auto *source = inherited.color)
                    mods.color = ImGuiMCP::ImVec4(source->color[0], source->color[1], source->color[2],
                                                  source->color[3]);
                if (const auto rect = s_layout.widgets.find(name); hasScreen() && rect != s_layout.widgets.end())
                {
                    mods.position = toFraction(rect->second.x, rect->second.y - s_layout.inkTops.at(name));
                    mods.laidOutWidth = rect->second.width;
                    if (inherited.table && !widget->isIcon())
                        mods.textAlign = inherited.table->align;
                }
                widget->applyGroupModifiers(mods);
            }
        }

        void placeInFreeform(const ContainerChild &item, const std::string &targetId)
        {
            const auto *target = ContainerTree::find(s_containers, targetId);
            const auto contents = s_layout.freeformContents.find(targetId);
            if (!target || target->layout != LayoutMode::None || target->children.size() < 2 ||
                contents == s_layout.freeformContents.end() || !hasScreen())
                return;

            const float gap = kDefaultGap * D3DRenderer::GetDisplayHeight();
            if (item.isContainer)
            {
                auto *container = ContainerTree::find(s_containers, item.id);
                const auto frame = s_layout.boxes.find(item.id);
                const auto place = WidgetGeometry::besideContents(
                    contents->second, frame == s_layout.boxes.end() ? LayoutRect{} : frame->second, container->anchorX,
                    container->anchorY, gap);
                const auto position = toFraction(place.x, place.y);
                container->position[0] = position.x;
                container->position[1] = position.y;
            }
            else if (auto *widget = findWidget(item.id))
            {
                const auto place = WidgetGeometry::besideContents(contents->second, {}, LayoutAlign::Start,
                                                                  LayoutAlign::Start, gap);
                widget->setBasePosition(toFraction(place.x, place.y));
            }
        }

        void releaseChild(const ContainerChild &child)
        {
            if (child.isContainer)
            {
                WidgetGeometry::releaseContainer(s_containers, child.id, s_layout.boxes, D3DRenderer::GetDisplayWidth(),
                                                 D3DRenderer::GetDisplayHeight());
                return;
            }

            if (auto *widget = findWidget(child.id))
                widget->bakeLayout();
            ContainerTree::detachChild(s_containers, child.id, false);
            s_outside.insert(child.id);
        }

        constexpr unsigned int kEdgeColor = IM_COL32(0, 0, 0, 200);
        constexpr float kSelectedMargin = 3.0f;

        void strokeRect(const LayoutRect &rect, unsigned int color, float thickness)
        {
            const float half = thickness / 2.0f;
            const float x1 = rect.x + rect.width;
            const float y1 = rect.y + rect.height;
            D3DRenderer::AddLine(rect.x - half, rect.y, x1 + half, rect.y, color, thickness);
            D3DRenderer::AddLine(rect.x - half, y1, x1 + half, y1, color, thickness);
            D3DRenderer::AddLine(rect.x, rect.y + half, rect.x, y1 - half, color, thickness);
            D3DRenderer::AddLine(x1, rect.y + half, x1, y1 - half, color, thickness);
        }

        void outline(const LayoutRect &rect, unsigned int color, float thickness, float margin = 0.0f)
        {
            const LayoutRect grown{rect.x - margin, rect.y - margin, rect.width + 2.0f * margin,
                                   rect.height + 2.0f * margin};
            strokeRect(grown, kEdgeColor, thickness + 2.0f);
            strokeRect(grown, color, thickness);
        }

        void outlineWidget(const std::string &name, unsigned int color, float thickness, float margin = 0.0f)
        {
            if (auto *widget = findWidget(name); widget && widget->isEnabled())
                if (const auto rect = widget->drawnRect())
                    outline(*rect, color, thickness, margin);
        }

        void outlineDescendantWidgets(const Container &container, unsigned int color)
        {
            for (const auto &child : container.children)
            {
                if (!child.isContainer)
                    outlineWidget(child.id, color, 1.0f);
                else if (const auto *nested = ContainerTree::find(s_containers, child.id))
                    outlineDescendantWidgets(*nested, color);
            }
        }
    }

    namespace detail
    {
        std::vector<Container> &containers() { return s_containers; }
        const std::vector<Widget *> &widgetsByDisplayName() { return s_sortedWidgets; }
        bool &showBounds() { return s_showBounds; }
        void markOverlayActive() { s_overlayActive = true; }

        Widget *findWidget(const std::string &name)
        {
            const auto it = s_byName.find(name);
            return it == s_byName.end() ? nullptr : it->second;
        }

        std::string displayNameOf(const std::string &widgetName)
        {
            auto *widget = findWidget(widgetName);
            return widget ? widget->displayName() : widgetName;
        }

        bool isOnHud(const std::string &widgetName)
        {
            return s_outside.contains(widgetName) || ContainerTree::parentOf(s_containers, widgetName, false);
        }

        std::vector<std::string> outsideWidgets()
        {
            std::vector<std::string> names;
            for (auto *widget : s_sortedWidgets)
                if (const std::string name = widget->widgetConfigName(); s_outside.contains(name))
                    names.push_back(name);
            return names;
        }

        std::string addContainer(const std::string &targetId)
        {
            Container created;
            created.id = "c" + std::to_string(s_nextId++);
            created.name = "Container " + created.id.substr(1);
            created.layout = LayoutMode::Row;
            created.position[0] = created.position[1] = 0.5f;
            created.anchorX = created.anchorY = LayoutAlign::Center;

            const ContainerChild item{true, created.id};
            s_containers.push_back(std::move(created));
            if (ContainerTree::moveInto(s_containers, item, targetId))
            {
                auto *container = ContainerTree::find(s_containers, item.id);
                container->anchorX = container->anchorY = LayoutAlign::Start;
                placeInFreeform(item, targetId);
            }
            return item.id;
        }

        void addWidget(const std::string &widgetName, const std::string &targetId)
        {
            auto *widget = findWidget(widgetName);
            if (!widget)
                return;

            const auto position = widget->basePosition();
            if (position.x == 0.0f && position.y == 0.0f)
                widget->setBasePosition(ImGuiMCP::ImVec2(0.5f, 0.5f));
            widget->setBaseSize(ContainerTree::sizeWhenAdded(
                s_containers, targetId, {widget->baseSize(), widget->isIcon()},
                [](const std::string &name) -> std::optional<ContainerTree::WidgetSize> {
                    const auto *neighbour = findWidget(name);
                    if (!neighbour || !neighbour->isEnabled())
                        return std::nullopt;
                    return ContainerTree::WidgetSize{neighbour->baseSize(), neighbour->isIcon()};
                }));
            widget->setEnabled(true);
            if (ContainerTree::moveInto(s_containers, {false, widgetName}, targetId))
                placeInFreeform({false, widgetName}, targetId);
            else
                s_outside.insert(widgetName);
        }

        void removeWidget(const std::string &widgetName)
        {
            if (auto *widget = findWidget(widgetName))
                widget->setEnabled(false);
            ContainerTree::detachChild(s_containers, widgetName, false);
            s_outside.erase(widgetName);
        }

        void moveItem(const ContainerChild &item, const std::string &targetId)
        {
            if (targetId.empty())
            {
                releaseChild(item);
                return;
            }

            const auto ratio = ContainerTree::moveKeepingSize(s_containers, item, targetId);
            if (!ratio)
                return;
            if (!item.isContainer)
            {
                s_outside.erase(item.id);
                if (auto *widget = findWidget(item.id))
                    widget->setBaseSize(widget->baseSize() * *ratio);
            }
            placeInFreeform(item, targetId);
        }

        void freezeContents(const std::string &containerId)
        {
            recompose(true);
            const auto positions =
                WidgetGeometry::freezeContents(s_containers, containerId, s_layout.widgets, s_layout.boxes,
                                               D3DRenderer::GetDisplayWidth(), D3DRenderer::GetDisplayHeight());
            for (const auto &[name, position] : positions)
                if (auto *widget = findWidget(name))
                    widget->setBasePosition(ImGuiMCP::ImVec2(position.x, position.y));
        }

        void ungroupContainer(const std::string &id)
        {
            const auto *container = ContainerTree::find(s_containers, id);
            if (!container)
                return;

            recompose(true);
            const std::vector<ContainerChild> orphans = container->children;
            for (const auto &child : orphans)
                releaseChild(child);

            ContainerTree::detachChild(s_containers, id, true);
            std::erase_if(s_containers, [&id](const Container &candidate) { return candidate.id == id; });
        }

        ContainerExport::Bundle exportContainer(const std::string &id)
        {
            ContainerExport::Bundle bundle;
            bundle.containers = ContainerExport::pick(s_containers, id, s_layout.boxes, D3DRenderer::GetDisplayWidth(),
                                                      D3DRenderer::GetDisplayHeight());
            for (const auto &name : ContainerExport::widgetsIn(bundle))
                if (auto *widget = findWidget(name))
                    widget->saveConfig(bundle.widgets);
            return bundle;
        }

        std::string importContainer(const ContainerExport::Bundle &bundle, const std::string &targetId)
        {
            const std::string id = ContainerExport::graft(s_containers, bundle, targetId, s_nextId);
            const auto names = ContainerExport::widgetsIn(bundle);
            for (const auto &name : names)
            {
                s_outside.erase(name);
                if (auto *widget = findWidget(name))
                    widget->configure(bundle.widgets);
            }
            for (const auto &name : names)
                if (auto *widget = findWidget(name); widget && widget->partner())
                    if (!widget->isIcon() ||
                        std::find(names.begin(), names.end(), widget->partner()->widgetConfigName()) == names.end())
                        widget->shareWithPartner();

            const auto *target = ContainerTree::find(s_containers, targetId);
            if (target && target->layout == LayoutMode::None && target->children.size() > 1 &&
                s_layout.freeformContents.contains(targetId))
            {
                auto *container = ContainerTree::find(s_containers, id);
                container->anchorX = container->anchorY = LayoutAlign::Start;
                placeInFreeform({true, id}, targetId);
            }
            return id;
        }

        std::unordered_set<std::string> containersWithOffScreenContent()
        {
            std::unordered_set<std::string> ids;
            for (const auto &name : s_offScreen)
                if (const auto *top = ContainerTree::topLevelAncestorOf(s_containers, name))
                    ids.insert(top->id);
            return ids;
        }

        void bringOnScreen(const std::string &containerId)
        {
            auto *container = ContainerTree::find(s_containers, containerId);
            const auto frame = s_layout.boxes.find(containerId);
            if (!container || frame == s_layout.boxes.end() || !hasScreen())
                return;

            const auto shift = WidgetGeometry::shiftOntoScreen(frame->second, D3DRenderer::GetDisplayWidth(),
                                                               D3DRenderer::GetDisplayHeight());
            const auto moved = toFraction(shift.x, shift.y);
            container->position[0] += moved.x;
            container->position[1] += moved.y;
        }
    }

    void setWidgets(const std::vector<Widget *> &widgets)
    {
        s_widgets = widgets;
        s_byName.clear();
        for (auto *widget : s_widgets)
            s_byName.emplace(widget->widgetConfigName(), widget);

        constexpr std::string_view textSuffix = "TextWidget";
        for (const auto &[name, widget] : s_byName)
        {
            if (!name.ends_with(textSuffix))
                continue;
            if (auto *icon = findWidget(name.substr(0, name.size() - textSuffix.size()) + "IconWidget"))
            {
                widget->setPartner(icon);
                icon->setPartner(widget);
            }
        }

        s_sortedWidgets = widgets;
        std::sort(s_sortedWidgets.begin(), s_sortedWidgets.end(),
                  [](Widget *left, Widget *right) { return left->displayName() < right->displayName(); });
    }

    void configure(const toml::table &root)
    {
        s_showBounds = root.at_path("layout.showBounds").value_or(true);

        s_containers = ContainerData::readAll(root);
        for (auto &container : s_containers)
            std::erase_if(container.children, [](const ContainerChild &child) {
                return !child.isContainer && !findWidget(child.id);
            });
        if (ContainerTree::sanitize(s_containers))
            SKSE::log::warn("Dropped container entries that did not form a tree");
        s_nextId = ContainerTree::nextIdAfter(s_containers);

        s_outside.clear();
        if (const auto *names = root.at_path("layout.outside").as_array())
            for (const auto &node : *names)
                if (const auto name = node.value<std::string>(); name && findWidget(*name))
                    s_outside.insert(*name);
        for (auto *widget : s_widgets)
            if (widget->isEnabled())
                s_outside.insert(widget->widgetConfigName());
        std::erase_if(s_outside, [](const std::string &name) {
            return ContainerTree::parentOf(s_containers, name, false) != nullptr;
        });

        markDirty();
    }

    void saveConfig(toml::table &root)
    {
        ContainerData::writeAll(s_containers, root);

        toml::array outside;
        for (const auto &name : outsideWidgets())
            outside.push_back(name);

        toml::table layout;
        layout.insert_or_assign("outside", std::move(outside));
        layout.insert_or_assign("showBounds", s_showBounds);
        root.insert_or_assign("layout", std::move(layout));
    }

    void renderOverlay()
    {
        const bool active = s_overlayActive;
        s_overlayActive = false;
        if (!active || !s_showBounds)
            return;

        constexpr unsigned int boxColor = IM_COL32(80, 200, 255, 150);
        constexpr unsigned int selectedColor = IM_COL32(255, 230, 60, 255);
        constexpr unsigned int memberColor = IM_COL32(255, 160, 40, 255);

        const ContainerChild &selected = selection();
        for (const auto &[id, rect] : s_layout.boxes)
            if (selected != ContainerChild{true, id} && rect.height > 0.0f)
                outline(rect, boxColor, 1.0f);

        if (!selected.isContainer)
        {
            const auto *widget = findWidget(selected.id);
            const auto slot = s_layout.widgets.find(selected.id);
            if (widget && widget->isShowing() && slot != s_layout.widgets.end() && slot->second.height > 0.0f)
                outline(slot->second, selectedColor, 2.0f, kSelectedMargin);
            else
                outlineWidget(selected.id, selectedColor, 2.0f, kSelectedMargin);
            return;
        }

        const auto *container = ContainerTree::find(s_containers, selected.id);
        if (!container)
            return;
        outlineDescendantWidgets(*container, memberColor);

        if (const auto frame = s_layout.boxes.find(selected.id); frame != s_layout.boxes.end() && frame->second.height > 0.0f)
            outline(frame->second, selectedColor, 2.0f, kSelectedMargin);
    }

    void markDirty() { s_dirty = true; }

    void recomposeIfDirty()
    {
        if (!s_dirty)
            return;
        s_dirty = false;
        recompose();
    }
}
