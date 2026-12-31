#pragma once

#include <cmath>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>

#include "WidgetContainer.h"

namespace InfoWidgets::TestSupport
{
    inline int g_failures = 0;
    inline int g_checks = 0;

    inline void check(bool condition, const std::string &what)
    {
        ++g_checks;
        if (condition)
            return;
        ++g_failures;
        std::printf("  FAIL: %s\n", what.c_str());
    }

    inline void checkNear(float actual, float expected, const std::string &what, float tolerance = 1e-6f)
    {
        check(std::fabs(actual - expected) < tolerance,
              what + " (expected " + std::to_string(expected) + ", got " + std::to_string(actual) + ")");
    }

    inline void checkRect(const LayoutRect &actual, const LayoutRect &expected, const std::string &what)
    {
        checkNear(actual.x, expected.x, what + ": x", 1e-2f);
        checkNear(actual.y, expected.y, what + ": y", 1e-2f);
        checkNear(actual.width, expected.width, what + ": width", 1e-2f);
        checkNear(actual.height, expected.height, what + ": height", 1e-2f);
    }

    inline ContainerChild widget(const std::string &name) { return ContainerChild{false, name}; }
    inline ContainerChild nested(const std::string &id) { return ContainerChild{true, id}; }

    inline Container make(const std::string &id, LayoutMode layout, std::vector<ContainerChild> children = {})
    {
        Container container;
        container.id = id;
        container.name = "Name of " + id;
        container.layout = layout;
        container.children = std::move(children);
        return container;
    }

    inline int report()
    {
        std::printf("\n%d checks, %d failure%s\n", g_checks, g_failures, g_failures == 1 ? "" : "s");
        return g_failures == 0 ? 0 : 1;
    }
}
