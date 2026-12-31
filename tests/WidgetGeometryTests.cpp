#include <cmath>
#include <string>

#include "WidgetGeometry.h"
#include "TestSupport.h"

using namespace InfoWidgets;
using namespace InfoWidgets::TestSupport;
using namespace InfoWidgets::WidgetGeometry;

namespace
{
    void testUnion()
    {
        std::printf("rect union\n");
        checkRect(unionOf({10, 10, 20, 10}, {40, 5, 10, 30}), {10, 5, 40, 30}, "union spans both");
        checkRect(unionOf({10, 10, 20, 20}, {12, 12, 4, 4}), {10, 10, 20, 20}, "contained rect changes nothing");
        checkRect(unionOf({0, 0, 0, 0}, {5, 5, 5, 5}), {0, 0, 10, 10}, "a degenerate rect still contributes its origin");
    }

    void testAnchorFactors()
    {
        std::printf("anchor factors\n");
        check(anchorFactor(LayoutAlign::Start) == 0.0f, "start anchors the leading edge");
        check(anchorFactor(LayoutAlign::Center) == 0.5f, "centre anchors the middle");
        check(anchorFactor(LayoutAlign::End) == 1.0f, "end anchors the trailing edge");
    }

    void testAnchorPoint()
    {
        std::printf("anchor point of a rect\n");

        const auto at = [](LayoutAlign x, LayoutAlign y, float expectedX, float expectedY, const std::string &what) {
            const Point point = anchorPointOf({100, 40, 60, 20}, x, y);
            check(std::fabs(point.x - expectedX) < 1e-4f && std::fabs(point.y - expectedY) < 1e-4f, what);
        };
        at(LayoutAlign::Start, LayoutAlign::Start, 100, 40, "top left");
        at(LayoutAlign::Center, LayoutAlign::Center, 130, 50, "centre");
        at(LayoutAlign::End, LayoutAlign::End, 160, 60, "bottom right");
        at(LayoutAlign::End, LayoutAlign::Start, 160, 40, "the axes are independent");
    }

    void testSlotAnchorKeepsAlignedTextInPlace()
    {
        std::printf("aligned text stays put when it leaves its slot\n");

        const LayoutRect slot{200, 0, 90, 0};
        constexpr float textWidth = 30.0f;
        for (const auto align : {LayoutAlign::Start, LayoutAlign::Center, LayoutAlign::End})
        {
            const float inSlot = slot.x + (slot.width - textWidth) * anchorFactor(align);
            const float freed = anchorPointOf(slot, align, LayoutAlign::Start).x - textWidth * anchorFactor(align);
            check(std::fabs(inSlot - freed) < 1e-4f, std::string(ContainerData::alignName(align)));
        }
    }

    void testReleaseContainer()
    {
        std::printf("a released container takes the position it was drawn at\n");

        std::vector<Container> containers{make("parent", LayoutMode::Row, {nested("child"), widget("A")}), make("child", LayoutMode::Row, {widget("B")})};
        containers[1].anchorX = LayoutAlign::End;
        containers[1].anchorY = LayoutAlign::Center;
        const RectsByName boxes{{"child", {100, 40, 100, 20}}};

        containers[0].sizeScale = 2.0f;
        containers[1].sizeScale = 1.5f;
        auto released = containers;
        releaseContainer(released, "child", boxes, 1000.0f, 500.0f);
        check(std::fabs(released[1].position[0] - 0.2f) < 1e-6f, "x marks the right edge");
        check(std::fabs(released[1].position[1] - 0.1f) < 1e-6f, "y marks the middle");
        checkNear(released[1].sizeScale, 3.0f, "it keeps the scale it was drawn at");
        check(released[0].children.size() == 1 && released[0].children[0].id == "A", "only the child is detached");

        const auto keepsPosition = [&](const RectsByName &frames, float width, float height, const std::string &what) {
            auto forest = containers;
            forest[1].position[0] = 0.7f;
            forest[1].position[1] = 0.6f;
            releaseContainer(forest, "child", frames, width, height);
            check(std::fabs(forest[1].position[0] - 0.7f) < 1e-6f && std::fabs(forest[1].position[1] - 0.6f) < 1e-6f,
                  what + " keeps the old position");
            check(forest[0].children.size() == 1, what + " still detaches");
        };
        keepsPosition({}, 1000.0f, 500.0f, "a missing box");
        keepsPosition(boxes, 0.0f, 500.0f, "no screen width");
        keepsPosition(boxes, 1000.0f, 0.0f, "no screen height");

        auto untouched = containers;
        releaseContainer(untouched, "missing", boxes, 1000.0f, 500.0f);
        check(untouched[0].children.size() == 2, "an unknown id changes nothing");
    }

    void testOffScreen()
    {
        std::printf("off-screen detection\n");
        const float w = 1920.0f;
        const float h = 1080.0f;

        check(!isOffScreen({0, 0, 10, 10}, w, h), "top-left corner is on screen");
        check(!isOffScreen({1910, 1070, 10, 10}, w, h), "flush against the far corner is on screen");
        check(!isOffScreen({-5, 10, 10, 10}, w, h), "partly visible counts as on screen");
        check(!isOffScreen({-9, 10, 10, 10}, w, h), "one visible pixel at the left edge still counts");
        check(!isOffScreen({10, -9, 10, 10}, w, h), "and at the top edge");
        check(isOffScreen({-10, 10, 10, 10}, w, h), "entirely past the left edge is off screen");
        check(isOffScreen({1920, 10, 10, 10}, w, h), "starting at the right edge is off screen");
        check(isOffScreen({10, -10, 10, 10}, w, h), "entirely above is off screen");
        check(isOffScreen({10, 1080, 10, 10}, w, h), "starting at the bottom edge is off screen");
    }

    void testShiftOntoScreen()
    {
        std::printf("shift that brings a rect back on screen\n");

        const auto shifted = [](const LayoutRect &rect, float expectedX, float expectedY, const std::string &what) {
            const Point shift = shiftOntoScreen(rect, 1000.0f, 500.0f);
            check(std::fabs(shift.x - expectedX) < 1e-4f && std::fabs(shift.y - expectedY) < 1e-4f,
                  what + " (got " + std::to_string(shift.x) + "," + std::to_string(shift.y) + ")");
        };
        shifted({100, 100, 50, 20}, 0, 0, "a visible rect stays");
        shifted({0, 0, 1000, 500}, 0, 0, "a rect that fills the screen stays");
        shifted({1200, 100, 50, 20}, -250, 0, "past the right edge");
        shifted({100, 600, 50, 20}, 0, -120, "past the bottom edge");
        shifted({-80, 100, 50, 20}, 80, 0, "past the left edge");
        shifted({100, -30, 50, 20}, 0, 30, "past the top edge");
        shifted({980, 490, 50, 20}, -30, -10, "partly outside on both axes");
        shifted({300, 200, 1400, 700}, -300, -200, "an oversized rect keeps its top left visible");
        shifted({-300, -200, 1400, 700}, 300, 200, "from the other side too");
    }
}

int main()
{
    testUnion();
    testAnchorFactors();
    testAnchorPoint();
    testSlotAnchorKeepsAlignedTextInPlace();
    testReleaseContainer();
    testOffScreen();
    testShiftOntoScreen();

    return report();
}
