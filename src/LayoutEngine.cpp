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

                constexpr int kMaxWrapPasses = 8;
                for (int pass = 0; pass < kMaxWrapPasses && !_freeform.empty(); ++pass)
                {
                    bool changed = false;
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

            void attachWidget(const std::string &name, YGNodeRef parent, bool parentIsFlow, float scale,
                              bool steadyWidth)
            {
                auto leaf = _lookup(name);
                if (!leaf)
                    return;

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
            }

            bool showsAnything(const Container &container) const
            {
                return std::any_of(container.children.begin(), container.children.end(), [&](const ContainerChild &child) {
                    if (!child.isContainer)
                        return _lookup(child.id).has_value();
                    const auto *nested = ContainerTree::find(_containers, child.id);
                    return nested && showsAnything(*nested);
                });
            }

            void attach(const Container &container, YGNodeRef parent, bool parentIsFlow)
            {
                const float scale = ContainerTree::scaleOf(_containers, container);
                const bool isFlow = container.layout != LayoutMode::None;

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

                for (const auto &child : container.children)
                {
                    if (!child.isContainer)
                        attachWidget(child.id, node, isFlow, scale, container.steadyWidth);
                    else if (const auto *nested = ContainerTree::find(_containers, child.id); nested && showsAnything(*nested))
                        attach(*nested, node, isFlow);
                }
                YGNodeInsertChild(parent, node, YGNodeGetChildCount(parent));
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
            WidgetGeometry::RectsByName _contents;
        };
    }

    Result compute(const ContainerTree::Forest &containers, float screenWidth, float screenHeight,
                   const LeafLookup &lookup)
    {
        return Pass(containers, screenWidth, screenHeight, lookup).run();
    }
}
