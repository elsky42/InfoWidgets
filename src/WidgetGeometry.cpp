#include "WidgetGeometry.h"

#include <algorithm>
#include <optional>

namespace InfoWidgets::WidgetGeometry
{
    LayoutRect unionOf(const LayoutRect &a, const LayoutRect &b)
    {
        const float x0 = std::min(a.x, b.x);
        const float y0 = std::min(a.y, b.y);
        const float x1 = std::max(a.x + a.width, b.x + b.width);
        const float y1 = std::max(a.y + a.height, b.y + b.height);
        return LayoutRect{x0, y0, x1 - x0, y1 - y0};
    }

    float anchorFactor(LayoutAlign align)
    {
        return static_cast<float>(align) * 0.5f;
    }

    Point anchorPointOf(const LayoutRect &rect, LayoutAlign anchorX, LayoutAlign anchorY)
    {
        return Point{rect.x + rect.width * anchorFactor(anchorX), rect.y + rect.height * anchorFactor(anchorY)};
    }

    Point besideContents(const LayoutRect &contents, const LayoutRect &item, LayoutAlign anchorX, LayoutAlign anchorY,
                         float gap)
    {
        return anchorPointOf({contents.x + contents.width + gap, contents.y, item.width, item.height}, anchorX, anchorY);
    }

    namespace
    {
        void placeAt(Container &container, const LayoutRect &rect, float screenWidth, float screenHeight)
        {
            const Point anchor = anchorPointOf(rect, container.anchorX, container.anchorY);
            container.position[0] = anchor.x / screenWidth;
            container.position[1] = anchor.y / screenHeight;
        }
    }

    void releaseContainer(ContainerTree::Forest &containers, const std::string &id, const RectsByName &boxes,
                          float screenWidth, float screenHeight)
    {
        auto *container = ContainerTree::find(containers, id);
        if (!container)
            return;

        const auto box = boxes.find(id);
        if (box != boxes.end() && screenWidth > 0.0f && screenHeight > 0.0f)
            placeAt(*container, box->second, screenWidth, screenHeight);

        container->sizeScale = ContainerTree::scaleOf(containers, *container);
        ContainerTree::detachChild(containers, id, true);
    }

    std::unordered_map<std::string, Point> freezeContents(ContainerTree::Forest &containers, const std::string &id,
                                                          const RectsByName &widgets, const RectsByName &boxes,
                                                          float screenWidth, float screenHeight)
    {
        std::unordered_map<std::string, Point> widgetPositions;
        const auto *container = ContainerTree::find(containers, id);
        if (!container || screenWidth <= 0.0f || screenHeight <= 0.0f)
            return widgetPositions;

        const auto own = boxes.find(id);
        const auto drawnOrCorner = [&](const RectsByName &rects, const std::string &name) -> std::optional<LayoutRect> {
            if (const auto rect = rects.find(name); rect != rects.end())
                return rect->second;
            if (own != boxes.end())
                return LayoutRect{own->second.x, own->second.y, 0.0f, 0.0f};
            return std::nullopt;
        };

        for (const auto &child : container->children)
        {
            const auto rect = drawnOrCorner(child.isContainer ? boxes : widgets, child.id);
            if (!rect)
                continue;
            if (!child.isContainer)
                widgetPositions[child.id] = Point{rect->x / screenWidth, rect->y / screenHeight};
            else if (auto *nested = ContainerTree::find(containers, child.id))
                placeAt(*nested, *rect, screenWidth, screenHeight);
        }
        return widgetPositions;
    }

    bool isOffScreen(const LayoutRect &rect, float screenWidth, float screenHeight)
    {
        return rect.x + rect.width <= 0.0f || rect.y + rect.height <= 0.0f ||
               rect.x >= screenWidth || rect.y >= screenHeight;
    }

    Point shiftOntoScreen(const LayoutRect &rect, float screenWidth, float screenHeight)
    {
        const auto shift = [](float start, float length, float limit) {
            const float fromEnd = std::min(0.0f, limit - (start + length));
            return start + fromEnd < 0.0f ? -start : fromEnd;
        };
        return Point{shift(rect.x, rect.width, screenWidth), shift(rect.y, rect.height, screenHeight)};
    }
}
