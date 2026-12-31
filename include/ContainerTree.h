#pragma once

#include <functional>
#include <optional>
#include <string>
#include <vector>

#include "WidgetContainer.h"

namespace InfoWidgets::ContainerTree
{
    using Forest = std::vector<Container>;

    Container *find(Forest &containers, const std::string &id);
    const Container *find(const Forest &containers, const std::string &id);

    const Container *parentOf(const Forest &containers, const std::string &childId, bool childIsContainer);

    bool isTopLevel(const Forest &containers, const Container &container);

    const Container *topLevelAncestorOf(const Forest &containers, const std::string &widgetName);

    const Container *tableOf(const Forest &containers, const Container &container);

    float scaleOf(const Forest &containers, const Container &container);

    void copyGapInside(Forest &containers, const std::string &id);

    bool wouldCycle(const Forest &containers, const std::string &containerId, const std::string &candidateChildId);

    void detachChild(Forest &containers, const std::string &childId, bool childIsContainer);
    bool moveInto(Forest &containers, const ContainerChild &child, const std::string &targetId);
    std::optional<float> moveKeepingSize(Forest &containers, const ContainerChild &child, const std::string &targetId);
    bool canShift(const Forest &containers, const ContainerChild &child, int by);
    bool shiftChild(Forest &containers, const ContainerChild &child, int by);

    struct WidgetSize
    {
        float size{0.0f};
        bool isIcon{false};
    };
    using WidgetSizeLookup = std::function<std::optional<WidgetSize>(const std::string &)>;

    float sizeWhenAdded(const Forest &containers, const std::string &targetId, const WidgetSize &added,
                        const WidgetSizeLookup &sizeOf);

    int siblingsShiftedByUngroup(const Forest &containers, const std::string &id);

    struct Inherited
    {
        const Container *positionedBy{nullptr};
        const Container *color{nullptr};
        float scale{1.0f};
        const Container *table{nullptr};
    };

    Inherited inheritedFor(const Forest &containers, const std::string &widgetName);

    bool sanitize(Forest &containers);

    int nextIdAfter(const Forest &containers);
}
