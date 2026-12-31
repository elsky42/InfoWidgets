#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "ContainerTree.h"

namespace InfoWidgets::WidgetGeometry
{
    using RectsByName = std::unordered_map<std::string, LayoutRect>;

    LayoutRect unionOf(const LayoutRect &a, const LayoutRect &b);

    float anchorFactor(LayoutAlign align);

    struct Point
    {
        float x{0.0f};
        float y{0.0f};
    };

    Point anchorPointOf(const LayoutRect &rect, LayoutAlign anchorX, LayoutAlign anchorY);

    Point besideContents(const LayoutRect &contents, const LayoutRect &item, LayoutAlign anchorX, LayoutAlign anchorY,
                         float gap);

    void releaseContainer(ContainerTree::Forest &containers, const std::string &id, const RectsByName &boxes,
                          float screenWidth, float screenHeight);

    std::unordered_map<std::string, Point> freezeContents(ContainerTree::Forest &containers, const std::string &id,
                                                          const RectsByName &widgets, const RectsByName &boxes,
                                                          float screenWidth, float screenHeight);

    bool isOffScreen(const LayoutRect &rect, float screenWidth, float screenHeight);

    Point shiftOntoScreen(const LayoutRect &rect, float screenWidth, float screenHeight);
}
