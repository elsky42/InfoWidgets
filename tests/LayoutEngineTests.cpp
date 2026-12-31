#include <algorithm>
#include <string>
#include <unordered_map>

#include "LayoutEngine.h"
#include "TestSupport.h"

using namespace InfoWidgets;
using namespace InfoWidgets::TestSupport;
using Forest = ContainerTree::Forest;

namespace
{
    constexpr float kWidth = 1000.0f;
    constexpr float kHeight = 500.0f;

    struct FakeWidget
    {
        float x{0.0f};
        float y{0.0f};
        float width{0.0f};
        float height{0.0f};
        bool isIcon{false};
        bool isShowing{true};
    };

    using Widgets = std::unordered_map<std::string, FakeWidget>;

    constexpr float kSteadyWidth = 30.0f;

    LayoutEngine::Result layOut(const Forest &forest, const Widgets &widgets)
    {
        return LayoutEngine::compute(
            forest, kWidth, kHeight, [&](const std::string &name) -> std::optional<LayoutEngine::Leaf> {
                const auto found = widgets.find(name);
                if (found == widgets.end())
                    return std::nullopt;
                const FakeWidget widget = found->second;
                LayoutEngine::Leaf leaf;
                leaf.position[0] = widget.x / kWidth;
                leaf.position[1] = widget.y / kHeight;
                leaf.isIcon = widget.isIcon;
                leaf.isShowing = widget.isShowing;
                leaf.measure = [widget](float scale, bool steadyWidth) -> std::optional<WidgetMetrics> {
                    const float width = std::max(widget.width, steadyWidth ? kSteadyWidth : 0.0f);
                    return WidgetMetrics{width * scale, 0.0f, widget.height * scale};
                };
                return leaf;
            });
    }

    Container make(const std::string &id, LayoutMode layout, float x, float y, std::vector<ContainerChild> children)
    {
        Container c = TestSupport::make(id, layout, std::move(children));
        c.align = LayoutAlign::Start;
        c.gap = 0.0f;
        c.position[0] = x / kWidth;
        c.position[1] = y / kHeight;
        return c;
    }

    void anchor(Container &container, LayoutAlign x, LayoutAlign y)
    {
        container.anchorX = x;
        container.anchorY = y;
    }

    void testRow()
    {
        std::printf("a row places its children side by side\n");

        Forest forest{make("row", LayoutMode::Row, 100, 50, {widget("A"), widget("B")})};
        forest[0].gap = 10.0f / kHeight;
        const auto result = layOut(forest, {{"A", {0, 0, 30, 20}}, {"B", {0, 0, 40, 10}}});

        checkRect(result.widgets.at("A"), {100, 50, 30, 20}, "first child");
        checkRect(result.widgets.at("B"), {140, 50, 40, 10}, "second child after the gap");
        checkRect(result.boxes.at("row"), {100, 50, 80, 20}, "the row wraps both");
    }

    void testAlignment()
    {
        std::printf("members align across the flow direction\n");

        const Widgets widgets{{"Big", {0, 0, 41, 31}}, {"Small", {0, 0, 10, 10}}};
        const auto place = [&](LayoutMode layout, LayoutAlign align) {
            Forest forest{make("flow", layout, 0, 0, {widget("Big"), widget("Small")})};
            forest[0].align = align;
            return layOut(forest, widgets).widgets.at("Small");
        };

        checkRect(place(LayoutMode::Row, LayoutAlign::Start), {41, 0, 10, 10}, "row, top");
        checkRect(place(LayoutMode::Row, LayoutAlign::Center), {41, 10.5f, 10, 10}, "row, centre keeps the half pixel");
        checkRect(place(LayoutMode::Row, LayoutAlign::End), {41, 21, 10, 10}, "row, bottom");
        checkRect(place(LayoutMode::Column, LayoutAlign::Start), {0, 31, 10, 10}, "column, left");
        checkRect(place(LayoutMode::Column, LayoutAlign::Center), {15.5f, 31, 10, 10},
                  "column, centre keeps the half pixel");
        checkRect(place(LayoutMode::Column, LayoutAlign::End), {31, 31, 10, 10}, "column, right");
    }

    void testInheritedMetricsReachTheLayout()
    {
        std::printf("scale is inherited, gap and steady width are not\n");

        Forest forest{
            make("outer", LayoutMode::Column, 0, 0, {nested("inner")}),
            make("inner", LayoutMode::Row, 0, 0, {widget("A"), widget("B")}),
        };
        forest[0].sizeScale = 2.0f;
        forest[0].gap = 50.0f / kHeight;
        forest[0].steadyWidth = true;
        forest[1].sizeScale = 1.5f;
        forest[1].gap = 10.0f / kHeight;
        forest[1].steadyWidth = true;

        const auto result = layOut(forest, {{"A", {0, 0, 5, 10}}, {"B", {0, 0, 40, 10}}});
        checkRect(result.widgets.at("A"), {0, 0, 90, 30}, "the steady width widens A, and the scales multiply");
        checkRect(result.widgets.at("B"), {120, 0, 120, 30}, "the gap is scaled too");

        forest[1].steadyWidth = false;
        const auto loose = layOut(forest, {{"A", {0, 0, 5, 10}}, {"B", {0, 0, 40, 10}}});
        checkRect(loose.widgets.at("A"), {0, 0, 15, 30}, "the outer container's steady width does not reach A");
    }

    void testNothingShownTakesNoRoom()
    {
        std::printf("unticked widgets and containers with nothing shown leave no gap\n");

        Forest forest{
            make("row", LayoutMode::Row, 0, 0, {widget("A"), widget("Off"), nested("off"), nested("bare"), widget("B")}),
            make("off", LayoutMode::Row, 0, 0, {widget("Off2"), nested("deep")}),
            make("deep", LayoutMode::Column, 0, 0, {widget("Off3")}),
            make("bare", LayoutMode::Row, 0, 0, {}),
        };
        forest[0].gap = 10.0f / kHeight;
        const Widgets shown{{"A", {0, 0, 30, 20}}, {"B", {0, 0, 40, 20}}};
        const auto result = layOut(forest, shown);
        checkRect(result.widgets.at("B"), {40, 0, 40, 20}, "B follows A after a single gap");
        checkRect(result.boxes.at("row"), {0, 0, 80, 20}, "and the row fits what is shown");
        check(!result.boxes.contains("off") && !result.boxes.contains("bare"), "nothing shown has no box");

        auto one = shown;
        one["Off3"] = {0, 0, 5, 5};
        check(layOut(forest, one).boxes.contains("off"), "one widget deep inside brings it back");

        const auto positions = WidgetGeometry::freezeContents(forest, "row", result.widgets, result.boxes, kWidth, kHeight);
        check(positions.contains("Off"), "freezing gives an unticked widget a place too");
        if (positions.contains("Off"))
            check(positions.at("Off").x == 0.0f && positions.at("Off").y == 0.0f, "at the container's corner");
    }

    void testFreeformKeepsRelativePositions()
    {
        std::printf("a freeform container keeps its widgets' relative positions\n");

        const Forest forest{make("free", LayoutMode::None, 300, 100, {widget("A"), widget("B"), nested("empty")}),
                            make("empty", LayoutMode::None, 60, 45, {})};
        const auto result = layOut(forest, {{"A", {50, 60, 10, 10}}, {"B", {80, 40, 20, 10}}});

        checkRect(result.widgets.at("A"), {300, 120, 10, 10}, "leftmost widget touches the left edge");
        checkRect(result.widgets.at("B"), {330, 100, 20, 10}, "topmost widget touches the top edge");
        checkRect(result.boxes.at("free"), {300, 100, 50, 30}, "the box wraps both");
    }

    void testPlacingBesideFreeformContents()
    {
        std::printf("an item placed beside freeform contents moves nothing else\n");

        const Widgets widgets{{"A", {700, 300, 10, 10}}, {"B", {760, 320, 20, 10}}, {"C", {0, 0, 30, 12}}};
        for (const auto align : {LayoutAlign::Start, LayoutAlign::Center, LayoutAlign::End})
        {
            Forest forest{
                make("free", LayoutMode::None, 100, 50, {widget("A"), widget("B")}),
                make("late", LayoutMode::Row, 10, 10, {widget("C")}),
            };
            anchor(forest[1], align, align);
            const auto before = layOut(forest, widgets);
            checkRect(before.freeformContents.at("free"), {700, 300, 80, 30}, "contents are in local coordinates");

            const auto place = WidgetGeometry::besideContents(before.freeformContents.at("free"), before.boxes.at("late"),
                                                              align, align, 5.0f);
            forest[1].position[0] = place.x / kWidth;
            forest[1].position[1] = place.y / kHeight;
            check(ContainerTree::moveInto(forest, nested("late"), "free"), "the item moves in");

            const auto after = layOut(forest, widgets);
            const std::string label = std::string(ContainerData::alignName(align)) + ": ";
            checkRect(after.widgets.at("A"), before.widgets.at("A"), label + "A stays");
            checkRect(after.widgets.at("B"), before.widgets.at("B"), label + "B stays");
            checkRect(after.widgets.at("C"), {185, 50, 30, 12}, label + "C lands to the right");
        }
    }

    void testSingleAxisAnchors()
    {
        std::printf("a top level anchor on one axis leaves the other alone\n");

        Forest forest{make("row", LayoutMode::Row, 500, 250, {widget("A")})};
        const Widgets widgets{{"A", {0, 0, 100, 40}}};
        anchor(forest[0], LayoutAlign::End, LayoutAlign::Start);
        checkRect(layOut(forest, widgets).widgets.at("A"), {400, 250, 100, 40}, "horizontal only");
        anchor(forest[0], LayoutAlign::Start, LayoutAlign::End);
        checkRect(layOut(forest, widgets).widgets.at("A"), {500, 210, 100, 40}, "vertical only");
    }

    void testTopLevelAnchor()
    {
        std::printf("a top level anchor shifts the whole container\n");

        Forest forest{make("row", LayoutMode::Row, 500, 250, {widget("A")})};
        anchor(forest[0], LayoutAlign::Center, LayoutAlign::End);
        const auto result = layOut(forest, {{"A", {0, 0, 100, 40}}});

        checkRect(result.boxes.at("row"), {450, 210, 100, 40}, "box");
        checkRect(result.widgets.at("A"), {450, 210, 100, 40}, "content");
    }

    void testTopLevelAnchorReachesEveryLevel()
    {
        std::printf("a top level anchor moves everything nested inside\n");

        Forest forest{
            make("outer", LayoutMode::Row, 500, 250, {nested("inner"), widget("A")}),
            make("inner", LayoutMode::Column, 0, 0, {widget("B")}),
        };
        const Widgets widgets{{"A", {0, 0, 60, 40}}, {"B", {0, 0, 40, 40}}};
        const auto before = layOut(forest, widgets);
        anchor(forest[0], LayoutAlign::End, LayoutAlign::Center);
        const auto after = layOut(forest, widgets);

        const float dx = -before.boxes.at("outer").width;
        const auto moved = [&](LayoutRect rect) {
            rect.x += dx;
            rect.y -= 20.0f;
            return rect;
        };
        checkRect(after.boxes.at("outer"), moved(before.boxes.at("outer")), "the container");
        checkRect(after.boxes.at("inner"), moved(before.boxes.at("inner")), "the nested container");
        checkRect(after.widgets.at("A"), moved(before.widgets.at("A")), "its widget");
        checkRect(after.widgets.at("B"), moved(before.widgets.at("B")), "the widget in the nested one");
    }

    void testAnchorInsideFreeformInsideFlow()
    {
        std::printf("anchors apply in a freeform container that sits in a flow\n");

        Forest forest{
            make("row", LayoutMode::Row, 0, 0, {nested("free"), widget("After")}),
            make("free", LayoutMode::None, 0, 0, {nested("left"), nested("right")}),
            make("left", LayoutMode::Row, 100, 100, {widget("A")}),
            make("right", LayoutMode::Row, 100, 100, {widget("B")}),
        };
        anchor(forest[2], LayoutAlign::End, LayoutAlign::Start);
        anchor(forest[3], LayoutAlign::Start, LayoutAlign::End);

        const auto result = layOut(forest, {{"A", {0, 0, 60, 20}}, {"B", {0, 0, 30, 10}}, {"After", {0, 0, 5, 5}}});

        checkRect(result.boxes.at("left"), {0, 10, 60, 20}, "right-anchored child ends at the shared point");
        checkRect(result.boxes.at("right"), {60, 0, 30, 10}, "bottom-anchored child ends above it");
        checkRect(result.boxes.at("free"), {0, 0, 90, 30}, "the freeform box fits the anchored children");
        checkRect(result.widgets.at("After"), {90, 0, 5, 5}, "the next sibling clears that box");
    }

    void testAnchorsSettleThroughNesting()
    {
        std::printf("anchors settle when the anchored size comes from deeper nesting\n");

        Forest forest{
            make("row", LayoutMode::Row, 0, 0, {nested("outer"), widget("After")}),
            make("outer", LayoutMode::None, 0, 0, {widget("A"), nested("inner")}),
            make("inner", LayoutMode::None, 200, 0, {widget("B"), nested("deep")}),
            make("deep", LayoutMode::Row, 50, 0, {widget("C")}),
        };
        anchor(forest[2], LayoutAlign::End, LayoutAlign::Start);
        anchor(forest[3], LayoutAlign::Center, LayoutAlign::Start);

        const auto result = layOut(forest, {{"A", {0, 0, 10, 10}},
                                            {"B", {0, 0, 10, 10}},
                                            {"C", {0, 0, 40, 10}},
                                            {"After", {0, 0, 5, 5}}});

        checkRect(result.boxes.at("inner"), {130, 0, 70, 10}, "inner ends at its position");
        checkRect(result.widgets.at("C"), {160, 0, 40, 10}, "deep is centred on its position");
        checkRect(result.widgets.at("After"), {200, 0, 5, 5}, "the sibling follows the settled width");
    }

    void testFreeformPositionMarksItsBox()
    {
        std::printf("a freeform container stays on its position with anchored children\n");

        Forest forest{
            make("free", LayoutMode::None, 300, 100, {nested("child")}),
            make("child", LayoutMode::Row, 50, 50, {widget("A")}),
        };
        anchor(forest[1], LayoutAlign::Center, LayoutAlign::Center);
        const auto result = layOut(forest, {{"A", {0, 0, 40, 20}}});

        checkRect(result.boxes.at("free"), {300, 100, 40, 20}, "box starts at the position");
    }

    void testReleaseKeepsContentInPlace()
    {
        std::printf("releasing a nested container leaves its content where it was drawn\n");

        const Widgets widgets{{"First", {0, 0, 70, 30}}, {"A", {0, 0, 5, 20}}, {"B", {0, 0, 40, 10}},
                              {"C", {0, 0, 5, 10}},      {"D", {0, 0, 5, 10}}};

        for (const auto parentLayout : {LayoutMode::Row, LayoutMode::Column, LayoutMode::None})
            for (const auto childLayout : {LayoutMode::Row, LayoutMode::Column, LayoutMode::None})
                for (const auto align : {LayoutAlign::Start, LayoutAlign::Center, LayoutAlign::End})
                {
                    Forest forest{
                        make("parent", parentLayout, 200, 100, {widget("First"), nested("child")}),
                        make("child", childLayout, 20, 60, {widget("A"), widget("B"), nested("inner")}),
                        make("inner", LayoutMode::Row, 10, 40, {widget("C"), widget("D")}),
                    };
                    forest[0].sizeScale = 2.0f;
                    forest[1].steadyWidth = true;
                    forest[1].gap = 0.02f;
                    forest[2].gap = 0.02f;
                    forest[1].sizeScale = 1.5f;
                    anchor(forest[1], align, align);

                    const auto before = layOut(forest, widgets);
                    WidgetGeometry::releaseContainer(forest, "child", before.boxes, kWidth, kHeight);
                    const auto after = layOut(forest, widgets);

                    const std::string label = std::string(ContainerData::layoutName(childLayout)) + " in " +
                                              std::string(ContainerData::layoutName(parentLayout)) + ", " +
                                              std::string(ContainerData::alignName(align)) + ": ";
                    check(ContainerTree::isTopLevel(forest, forest[1]), label + "released");
                    for (const std::string name : {"A", "B", "C", "D"})
                        checkRect(after.widgets.at(name), before.widgets.at(name), label + name);
                }
    }

    void testSwitchingToFreeKeepsContentsInPlace()
    {
        std::printf("switching a flow container to free leaves its contents where they were drawn\n");

        for (const auto layout : {LayoutMode::Row, LayoutMode::Column})
            for (const auto align : {LayoutAlign::Start, LayoutAlign::Center, LayoutAlign::End})
            {
                Widgets widgets{{"A", {500, 250, 5, 20}}, {"B", {500, 250, 40, 10}}, {"C", {0, 0, 20, 30}}, {"D", {0, 0, 9, 9}}};
                Forest forest{
                    make("flow", layout, 400, 200, {widget("A"), widget("B"), nested("inner"), nested("empty")}),
                    make("inner", LayoutMode::Row, 900, 10, {widget("C"), widget("D")}),
                    make("empty", LayoutMode::Row, 0, 0, {}),
                };
                forest[0].align = align;
                forest[0].gap = 0.02f;
                forest[0].sizeScale = 1.5f;
                forest[0].steadyWidth = true;
                anchor(forest[0], align, align);
                anchor(forest[1], align, align);

                const auto before = layOut(forest, widgets);
                const auto positions =
                    WidgetGeometry::freezeContents(forest, "flow", before.widgets, before.boxes, kWidth, kHeight);
                check(positions.size() == 2, "only direct widgets get a position");
                for (const auto &[name, position] : positions)
                {
                    widgets.at(name).x = position.x * kWidth;
                    widgets.at(name).y = position.y * kHeight;
                }
                forest[0].layout = LayoutMode::None;
                const auto after = layOut(forest, widgets);

                const std::string label = std::string(ContainerData::layoutName(layout)) + ", " +
                                          std::string(ContainerData::alignName(align)) + ": ";
                for (const std::string name : {"A", "B", "C", "D"})
                    checkRect(after.widgets.at(name), before.widgets.at(name), label + name);
                checkRect(after.boxes.at("flow"), before.boxes.at("flow"), label + "container");
            }

        Forest forest{make("flow", LayoutMode::Row, 0, 0, {widget("A")})};
        check(WidgetGeometry::freezeContents(forest, "flow", {{"A", {1, 1, 1, 1}}}, {}, 0.0f, kHeight).empty(),
              "nothing is captured without a screen size");
        check(WidgetGeometry::freezeContents(forest, "ghost", {}, {}, kWidth, kHeight).empty(),
              "nor for an unknown container");
    }

    Forest summonsTable()
    {
        Forest forest{
            make("table", LayoutMode::Table, 100, 50, {nested("r1"), nested("r2")}),
            make("r1", LayoutMode::Row, 0, 0, {widget("Icon1"), widget("Text1")}),
            make("r2", LayoutMode::Row, 0, 0, {widget("Icon2"), widget("Text2")}),
        };
        forest[0].gap = 5.0f / kHeight;
        forest[0].columnGap = 10.0f / kHeight;
        forest[1].gap = 70.0f / kHeight;
        return forest;
    }

    const Widgets kSummons{{"Icon1", {0, 0, 12, 20, true}}, {"Text1", {0, 0, 50, 10}},
                           {"Icon2", {0, 0, 20, 20, true}}, {"Text2", {0, 0, 30, 10}}};

    void testTableLinesUpColumns()
    {
        std::printf("a table lines up the items of its rows in columns\n");

        auto forest = summonsTable();
        auto result = layOut(forest, kSummons);
        checkRect(result.widgets.at("Icon1"), {104, 50, 12, 20}, "a narrow icon is centered in its column");
        checkRect(result.widgets.at("Icon2"), {100, 75, 20, 20}, "the widest icon fills it");
        checkRect(result.widgets.at("Text1"), {130, 50, 50, 10}, "texts start together, the gap of the row is not used");
        checkRect(result.widgets.at("Text2"), {130, 75, 50, 10}, "and get the width of their column");
        checkRect(result.boxes.at("r1"), {100, 50, 80, 20}, "a row is as wide as the table");
        checkRect(result.boxes.at("r2"), {100, 75, 80, 20}, "every row is");
        checkRect(result.boxes.at("table"), {100, 50, 80, 45}, "the table wraps its rows");

        anchor(forest[0], LayoutAlign::End, LayoutAlign::Center);
        checkRect(layOut(forest, kSummons).boxes.at("table"), {20, 27.5f, 80, 45}, "its anchor uses the final size");

        anchor(forest[0], LayoutAlign::Start, LayoutAlign::Start);
        forest[0].sizeScale = 2.0f;
        checkRect(layOut(forest, kSummons).widgets.at("Text2"), {160, 100, 100, 20}, "the scale reaches gaps and columns");
    }

    void testTableHiddenItems()
    {
        std::printf("hidden rows close up, hidden items keep their place\n");

        const auto forest = summonsTable();
        auto widgets = kSummons;
        widgets.at("Icon1").isShowing = widgets.at("Text1").isShowing = false;
        auto result = layOut(forest, widgets);
        checkRect(result.widgets.at("Icon2"), {100, 50, 20, 20}, "the next row moves up");
        checkRect(result.boxes.at("table"), {100, 50, 60, 20}, "a hidden row does not widen the columns");
        checkRect(result.widgets.at("Text1"), {100, 50, 0, 0}, "a hidden widget still belongs to the layout");
        checkRect(result.boxes.at("r1"), {100, 50, 0, 0}, "and so does its row");

        widgets.at("Text1").isShowing = true;
        checkRect(layOut(forest, widgets).widgets.at("Text1"), {130, 50, 50, 10}, "one hidden item keeps its place");

        widgets = kSummons;
        widgets.erase("Icon1");
        checkRect(layOut(forest, widgets).widgets.at("Text1"), {130, 50, 50, 10}, "also when it is off the HUD");
        widgets.erase("Icon2");
        checkRect(layOut(forest, widgets).widgets.at("Text1"), {100, 50, 50, 10}, "a column off the HUD takes no room");

        widgets = kSummons;
        for (auto &[name, item] : widgets)
            item.isShowing = false;
        checkRect(layOut(forest, widgets).boxes.at("table"), {100, 50, 0, 0}, "nothing showing takes no room");
    }

    void testTableContents()
    {
        std::printf("a table takes rows of any length and other items\n");

        auto forest = summonsTable();
        forest[2].children = {widget("Icon2"), nested("free"), widget("Text2")};
        forest.push_back(make("free", LayoutMode::None, 0, 0, {widget("P"), widget("Q")}));
        forest[0].children.insert(forest[0].children.begin(), widget("Title"));
        auto widgets = kSummons;
        widgets["Title"] = {0, 0, 200, 15};
        widgets["P"] = {0, 0, 10, 20};
        widgets["Q"] = {10, 0, 20, 20};

        const auto result = layOut(forest, widgets);
        checkRect(result.widgets.at("Title"), {100, 50, 200, 15}, "a widget on its own is not a column");
        checkRect(result.widgets.at("Text1"), {130, 70, 50, 10}, "a shorter row uses the first columns");
        checkRect(result.boxes.at("free"), {140, 95, 30, 20}, "a container is centered in its column");
        checkRect(result.widgets.at("Q"), {150, 95, 20, 20}, "with its contents");
        checkRect(result.widgets.at("Text2"), {190, 95, 30, 10}, "the third column follows the second");

        widgets["Title"].width = 40;
        forest[0].align = LayoutAlign::Center;
        const auto centered = layOut(forest, widgets);
        checkRect(centered.widgets.at("Title"), {140, 50, 40, 15}, "the alignment of the table places a widget on its own");
        checkRect(centered.widgets.at("Icon1"), {104, 70, 12, 20}, "and leaves the columns where they are");
        checkRect(centered.widgets.at("Text1"), {130, 70, 50, 10}, "with room for a text to align in");

        Forest nestedTables = summonsTable();
        nestedTables.push_back(make("outer", LayoutMode::Column, 100, 50, {nested("table"), widget("Below")}));
        widgets["Below"] = {0, 0, 10, 10};
        const auto inner = layOut(nestedTables, widgets);
        checkRect(inner.widgets.at("Text2"), {130, 75, 50, 10}, "a table works inside a column");
        checkRect(inner.widgets.at("Below"), {100, 95, 10, 10}, "which makes room for it");
    }

    void testMeasureFailure()
    {
        std::printf("a widget that cannot be measured yet is reported\n");

        const Forest forest{make("row", LayoutMode::Row, 0, 0, {widget("A"), widget("Unknown")})};
        const auto failed = LayoutEngine::compute(
            forest, kWidth, kHeight, [](const std::string &name) -> std::optional<LayoutEngine::Leaf> {
                if (name != "A")
                    return std::nullopt;
                LayoutEngine::Leaf leaf;
                leaf.measure = [](float, int) { return std::optional<WidgetMetrics>{}; };
                return leaf;
            });
        check(failed.measureFailed, "failure is reported");
        check(failed.widgets.count("Unknown") == 0, "an unknown widget is skipped");
        check(!layOut(forest, {{"A", {0, 0, 1, 1}}}).measureFailed, "success is not");
    }
}

int main()
{
    testRow();
    testAlignment();
    testInheritedMetricsReachTheLayout();
    testNothingShownTakesNoRoom();
    testFreeformKeepsRelativePositions();
    testPlacingBesideFreeformContents();
    testSingleAxisAnchors();
    testTopLevelAnchor();
    testTopLevelAnchorReachesEveryLevel();
    testAnchorInsideFreeformInsideFlow();
    testAnchorsSettleThroughNesting();
    testFreeformPositionMarksItsBox();
    testReleaseKeepsContentInPlace();
    testSwitchingToFreeKeepsContentsInPlace();
    testTableLinesUpColumns();
    testTableHiddenItems();
    testTableContents();
    testMeasureFailure();

    return report();
}
