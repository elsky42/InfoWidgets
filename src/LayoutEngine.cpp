#include "LayoutEngine.h"

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <yoga/Yoga.h>

namespace InfoWidgets::LayoutEngine
{
    namespace
    {
        constexpr float kSettled = 1e-3f;

        struct MeasureContext
        {
            std::string name;
            Leaf leaf;
            float scale{1.0f};
            bool steadyWidth{false};
            float inkTop{0.0f};
            bool failed{false};
        };

        struct Placement
        {
            float x{0.0f};
            float y{0.0f};
            LayoutAlign anchorX{LayoutAlign::Start};
            LayoutAlign anchorY{LayoutAlign::Start};
        };

        struct Cell
        {
            YGNodeRef node{nullptr};
            bool centered{false};
        };

        struct Table
        {
            std::vector<std::vector<Cell>> rows;
            std::vector<ContainerChild> hidden;
        };

        YGSize measureLeaf(YGNodeConstRef node, float, YGMeasureMode, float, YGMeasureMode)
        {
            auto *context = static_cast<MeasureContext *>(YGNodeGetContext(node));
            const auto metrics = context->leaf.measure(context->scale, context->steadyWidth);
            context->failed = !metrics;
            if (!metrics)
                return YGSize{0.0f, 0.0f};

            context->inkTop = metrics->inkTop;
            return YGSize{metrics->width, metrics->inkHeight};
        }

        YGAlign alignOf(LayoutAlign align)
        {
            switch (align)
            {
            case LayoutAlign::Center:
                return YGAlignCenter;
            case LayoutAlign::End:
                return YGAlignFlexEnd;
            case LayoutAlign::Start:
            default:
                return YGAlignFlexStart;
            }
        }

        YGConfigRef layoutConfig()
        {
            static const YGConfigRef config = [] {
                YGConfigRef created = YGConfigNew();
                // Yoga rounds to whole pixels by default, which leaves a half pixel
                // of error when centring odd differences. We draw at float positions.
                YGConfigSetPointScaleFactor(created, 0.0f);
                return created;
            }();
            return config;
        }

        class Pass
        {
        public:
            Pass(const ContainerTree::Forest &containers, float screenWidth, float screenHeight,
                 const LeafLookup &lookup)
                : _containers(containers), _screenWidth(screenWidth), _screenHeight(screenHeight), _lookup(lookup),
                  _root(YGNodeNewWithConfig(layoutConfig()))
            {
            }

            ~Pass() { YGNodeFreeRecursive(_root); }

            Pass(const Pass &) = delete;
            Pass &operator=(const Pass &) = delete;

            Result run()
            {
                YGNodeStyleSetWidth(_root, _screenWidth);
                YGNodeStyleSetHeight(_root, _screenHeight);
                for (const auto &container : _containers)
                    if (ContainerTree::isTopLevel(_containers, container))
                        attach(container, _root, false);

                YGNodeCalculateLayout(_root, _screenWidth, _screenHeight, YGDirectionLTR);

                const std::size_t maxPasses = 2 * _containers.size() + 2;
                for (std::size_t pass = 0; pass < maxPasses && !(_freeform.empty() && _tables.empty()); ++pass)
                {
                    bool changed = sizeColumns();
                    for (const auto &container : _containers)
                        if (ContainerTree::isTopLevel(_containers, container))
                            changed |= shrinkWrap(container);
                    if (!changed)
                        break;
                    YGNodeCalculateLayout(_root, _screenWidth, _screenHeight, YGDirectionLTR);
                }

                Result result;
                result.freeformContents = _contents;
                for (std::size_t i = 0; i < YGNodeGetChildCount(_root); ++i)
                {
                    YGNodeRef node = YGNodeGetChild(_root, i);
                    const Placement &placement = _placements.at(node);
                    collect(node, -YGNodeLayoutGetWidth(node) * WidgetGeometry::anchorFactor(placement.anchorX),
                            -YGNodeLayoutGetHeight(node) * WidgetGeometry::anchorFactor(placement.anchorY), result);
                }
                return result;
            }

        private:
            void placeAbsolute(YGNodeRef node, const float position[2], LayoutAlign anchorX, LayoutAlign anchorY)
            {
                const Placement placement{position[0] * _screenWidth, position[1] * _screenHeight, anchorX, anchorY};
                YGNodeStyleSetPositionType(node, YGPositionTypeAbsolute);
                YGNodeStyleSetPosition(node, YGEdgeLeft, placement.x);
                YGNodeStyleSetPosition(node, YGEdgeTop, placement.y);
                _placements.emplace(node, placement);
            }

            YGNodeRef attachWidget(const std::string &name, YGNodeRef parent, bool parentIsFlow, float scale,
                                   bool steadyWidth)
            {
                auto leaf = _lookup(name);
                if (!leaf)
                    return nullptr;

                auto context = std::make_unique<MeasureContext>();
                context->name = name;
                context->leaf = std::move(*leaf);
                context->scale = scale;
                context->steadyWidth = steadyWidth;

                YGNodeRef node = YGNodeNewWithConfig(layoutConfig());
                YGNodeSetContext(node, context.get());
                YGNodeSetMeasureFunc(node, measureLeaf);
                if (!parentIsFlow)
                    placeAbsolute(node, context->leaf.position, LayoutAlign::Start, LayoutAlign::Start);
                YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
                _measures.push_back(std::move(context));
                return node;
            }

            bool hasAny(const ContainerChild &child, const std::function<bool(const Leaf &)> &wanted) const
            {
                if (!child.isContainer)
                {
                    const auto leaf = _lookup(child.id);
                    return leaf && wanted(*leaf);
                }
                const auto *nested = ContainerTree::find(_containers, child.id);
                return nested && std::any_of(nested->children.begin(), nested->children.end(),
                                             [&](const ContainerChild &inner) { return hasAny(inner, wanted); });
            }

            bool isOnHud(const ContainerChild &child) const
            {
                return hasAny(child, [](const Leaf &) { return true; });
            }

            bool isShowing(const ContainerChild &child) const
            {
                return hasAny(child, [](const Leaf &leaf) { return leaf.isShowing; });
            }

            const Container *rowOf(const ContainerChild &child) const
            {
                const auto *nested = child.isContainer ? ContainerTree::find(_containers, child.id) : nullptr;
                return nested && nested->layout == LayoutMode::Row ? nested : nullptr;
            }

            YGNodeRef attachChild(const ContainerChild &child, YGNodeRef parent, bool parentIsFlow, float scale,
                                  bool steadyWidth)
            {
                if (!child.isContainer)
                    return attachWidget(child.id, parent, parentIsFlow, scale, steadyWidth);
                return isOnHud(child) ? attach(*ContainerTree::find(_containers, child.id), parent, parentIsFlow) : nullptr;
            }

            void attachRows(const Container &container, YGNodeRef node, float scale)
            {
                Table table;
                std::vector<bool> usedColumns;
                for (const auto &child : container.children)
                {
                    const auto *row = isShowing(child) ? rowOf(child) : nullptr;
                    if (!row)
                        continue;
                    usedColumns.resize(std::max(usedColumns.size(), row->children.size()));
                    for (std::size_t i = 0; i < row->children.size(); ++i)
                        usedColumns[i] = usedColumns[i] || isOnHud(row->children[i]);
                }

                for (const auto &child : container.children)
                {
                    if (!isShowing(child))
                        table.hidden.push_back(child);
                    else if (const auto *row = rowOf(child))
                        table.rows.push_back(attachRow(*row, node, usedColumns, container.columnGap * _screenHeight * scale));
                    else
                        attachChild(child, node, true, scale, container.steadyWidth);
                }
                _tables.emplace(node, std::move(table));
            }

            std::vector<Cell> attachRow(const Container &row, YGNodeRef parent, const std::vector<bool> &usedColumns,
                                        float columnGap)
            {
                YGNodeRef node = YGNodeNewWithConfig(layoutConfig());
                YGNodeStyleSetFlexDirection(node, YGFlexDirectionRow);
                YGNodeStyleSetAlignItems(node, alignOf(row.align));
                YGNodeStyleSetAlignSelf(node, YGAlignStretch);
                YGNodeStyleSetGap(node, YGGutterAll, columnGap);
                YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
                _boxes.emplace(node, row.id);

                const float scale = ContainerTree::scaleOf(_containers, row);
                std::vector<Cell> cells;
                for (std::size_t i = 0; i < row.children.size(); ++i)
                {
                    if (!usedColumns[i])
                        continue;
                    const auto &child = row.children[i];
                    Cell cell{attachChild(child, node, true, scale, row.steadyWidth), child.isContainer};
                    if (!cell.node)
                    {
                        cell.node = YGNodeNewWithConfig(layoutConfig());
                        YGNodeInsertChild(node, cell.node, YGNodeGetChildCount(node));
                    }
                    else if (!child.isContainer)
                    {
                        cell.centered = _lookup(child.id)->isIcon;
                    }
                    cells.push_back(cell);
                }
                return cells;
            }

            bool sizeColumns()
            {
                bool changed = false;
                for (const auto &[node, table] : _tables)
                {
                    std::vector<float> widths;
                    for (const auto &row : table.rows)
                    {
                        widths.resize(std::max(widths.size(), row.size()));
                        for (std::size_t i = 0; i < row.size(); ++i)
                            widths[i] = std::max(widths[i], YGNodeLayoutGetWidth(row[i].node));
                    }

                    for (const auto &row : table.rows)
                        for (std::size_t i = 0; i < row.size(); ++i)
                        {
                            YGNodeRef cell = row[i].node;
                            if (row[i].centered)
                            {
                                const float margin = (widths[i] - YGNodeLayoutGetWidth(cell)) / 2.0f;
                                changed |= !isSettled(YGNodeStyleGetMargin(cell, YGEdgeHorizontal), margin);
                                YGNodeStyleSetMargin(cell, YGEdgeHorizontal, margin);
                            }
                            else
                            {
                                changed |= !isSettled(YGNodeStyleGetMinWidth(cell), widths[i]);
                                YGNodeStyleSetMinWidth(cell, widths[i]);
                            }
                        }
                }
                return changed;
            }

            YGNodeRef attach(const Container &container, YGNodeRef parent, bool parentIsFlow)
            {
                const float scale = ContainerTree::scaleOf(_containers, container);
                const bool isFlow = container.layout != LayoutMode::None;
                const bool isTable = container.layout == LayoutMode::Table;

                YGNodeRef node = YGNodeNewWithConfig(layoutConfig());
                if (isFlow)
                {
                    YGNodeStyleSetFlexDirection(node, container.layout == LayoutMode::Row ? YGFlexDirectionRow
                                                                                         : YGFlexDirectionColumn);
                    YGNodeStyleSetAlignItems(node, alignOf(container.align));
                    YGNodeStyleSetGap(node, YGGutterAll, container.gap * _screenHeight * scale);
                }
                else
                {
                    _freeform.emplace(container.id, node);
                }

                if (!parentIsFlow)
                    placeAbsolute(node, container.position, container.anchorX, container.anchorY);
                _boxes.emplace(node, container.id);

                if (isTable)
                    attachRows(container, node, scale);
                else
                    for (const auto &child : container.children)
                        attachChild(child, node, isFlow, scale, container.steadyWidth);
                YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
                return node;
            }

            static bool isSettled(YGValue current, float wanted)
            {
                return current.unit == YGUnitPoint && std::fabs(current.value - wanted) < kSettled;
            }

            // A layout:none container has no intrinsic size: its children are out of
            // flow, so Yoga measures it as zero and a flow parent reserves no room for
            // it. Give it the bounds of its children and pull them back to its origin,
            // so it behaves as one shrink-wrapped block. Innermost first. A nested block
            // only reports its wrapped size once the layout has been recalculated, so
            // this says whether anything changed and the caller repeats until it settles.
            bool shrinkWrap(const Container &container)
            {
                bool changed = false;
                for (const auto &child : container.children)
                    if (child.isContainer)
                        if (const auto *nested = ContainerTree::find(_containers, child.id))
                            changed |= shrinkWrap(*nested);

                const auto found = _freeform.find(container.id);
                if (found == _freeform.end())
                    return changed;

                YGNodeRef node = found->second;
                const std::size_t count = YGNodeGetChildCount(node);
                if (count == 0)
                    return changed;

                std::vector<LayoutRect> rects;
                rects.reserve(count);
                for (std::size_t i = 0; i < count; ++i)
                {
                    YGNodeRef kid = YGNodeGetChild(node, i);
                    const Placement &placement = _placements.at(kid);
                    const float width = YGNodeLayoutGetWidth(kid);
                    const float height = YGNodeLayoutGetHeight(kid);
                    rects.push_back(LayoutRect{placement.x - width * WidgetGeometry::anchorFactor(placement.anchorX),
                                               placement.y - height * WidgetGeometry::anchorFactor(placement.anchorY),
                                               width, height});
                }

                LayoutRect bounds = rects.front();
                for (const auto &rect : rects)
                    bounds = WidgetGeometry::unionOf(bounds, rect);

                bool settled = isSettled(YGNodeStyleGetWidth(node), bounds.width) &&
                               isSettled(YGNodeStyleGetHeight(node), bounds.height);
                for (std::size_t i = 0; i < count; ++i)
                {
                    YGNodeRef kid = YGNodeGetChild(node, i);
                    const float left = rects[i].x - bounds.x;
                    const float top = rects[i].y - bounds.y;
                    settled = settled && isSettled(YGNodeStyleGetPosition(kid, YGEdgeLeft), left) &&
                              isSettled(YGNodeStyleGetPosition(kid, YGEdgeTop), top);
                    YGNodeStyleSetPosition(kid, YGEdgeLeft, left);
                    YGNodeStyleSetPosition(kid, YGEdgeTop, top);
                }

                _contents[container.id] = bounds;
                YGNodeStyleSetWidth(node, bounds.width);
                YGNodeStyleSetHeight(node, bounds.height);
                return changed || !settled;
            }

            void collectHidden(const ContainerChild &child, float left, float top, Result &out) const
            {
                if (!child.isContainer)
                {
                    if (_lookup(child.id))
                    {
                        out.widgets[child.id] = LayoutRect{left, top, 0.0f, 0.0f};
                        out.inkTops[child.id] = 0.0f;
                    }
                }
                else if (const auto *nested = ContainerTree::find(_containers, child.id))
                {
                    out.boxes[child.id] = LayoutRect{left, top, 0.0f, 0.0f};
                    for (const auto &inner : nested->children)
                        collectHidden(inner, left, top, out);
                }
            }

            void collect(YGNodeRef node, float parentLeft, float parentTop, Result &out) const
            {
                const float left = parentLeft + YGNodeLayoutGetLeft(node);
                const float top = parentTop + YGNodeLayoutGetTop(node);
                const LayoutRect rect{left, top, YGNodeLayoutGetWidth(node), YGNodeLayoutGetHeight(node)};

                if (const auto *context = static_cast<MeasureContext *>(YGNodeGetContext(node)))
                {
                    out.widgets[context->name] = rect;
                    out.inkTops[context->name] = context->inkTop;
                    out.measureFailed = out.measureFailed || context->failed;
                }
                if (const auto box = _boxes.find(node); box != _boxes.end())
                    out.boxes[box->second] = rect;
                if (const auto table = _tables.find(node); table != _tables.end())
                    for (const auto &child : table->second.hidden)
                        collectHidden(child, left, top, out);

                for (std::size_t i = 0; i < YGNodeGetChildCount(node); ++i)
                    collect(YGNodeGetChild(node, i), left, top, out);
            }

            const ContainerTree::Forest &_containers;
            float _screenWidth;
            float _screenHeight;
            const LeafLookup &_lookup;
            YGNodeRef _root;
            std::vector<std::unique_ptr<MeasureContext>> _measures;
            std::unordered_map<YGNodeRef, Placement> _placements;
            std::unordered_map<YGNodeRef, std::string> _boxes;
            std::unordered_map<std::string, YGNodeRef> _freeform;
            std::unordered_map<YGNodeRef, Table> _tables;
            WidgetGeometry::RectsByName _contents;
        };
    }

    Result compute(const ContainerTree::Forest &containers, float screenWidth, float screenHeight,
                   const LeafLookup &lookup)
    {
        return Pass(containers, screenWidth, screenHeight, lookup).run();
    }
}
