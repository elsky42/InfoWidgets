#pragma once

#include <functional>
#include <optional>
#include <string>
#include <unordered_map>

#include "ContainerTree.h"
#include "WidgetGeometry.h"

namespace InfoWidgets::LayoutEngine
{
    struct Leaf
    {
        float position[2]{0.0f, 0.0f};
        std::function<std::optional<WidgetMetrics>(float scale, bool steadyWidth)> measure;
        bool isIcon{false};
        bool isShowing{true};
    };

    using LeafLookup = std::function<std::optional<Leaf>(const std::string &widgetName)>;

    struct Result
    {
        WidgetGeometry::RectsByName widgets;
        WidgetGeometry::RectsByName boxes;
        WidgetGeometry::RectsByName freeformContents;
        std::unordered_map<std::string, float> inkTops;
        bool measureFailed{false};
    };

    Result compute(const ContainerTree::Forest &containers, float screenWidth, float screenHeight,
                   const LeafLookup &lookup);
}
