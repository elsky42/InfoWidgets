#include <cmath>
#include <set>
#include <sstream>
#include <string>

#include "WidgetContainer.h"
#include "TestSupport.h"

using namespace InfoWidgets;
using namespace InfoWidgets::TestSupport;

namespace
{
    std::set<std::string> keysOf(const toml::table &table)
    {
        std::set<std::string> keys;
        for (const auto &[key, value] : table)
            keys.insert(std::string(key.str()));
        return keys;
    }

    Container populated()
    {
        Container container;
        container.id = "c7";
        container.name = "Resists";
        container.layout = LayoutMode::Column;
        container.align = LayoutAlign::End;
        container.gap = 0.0125f;
        container.columnGap = 0.0175f;
        container.steadyWidth = true;
        container.position[0] = 0.62f;
        container.position[1] = 0.31f;
        container.sizeScale = 1.35f;
        container.anchorX = LayoutAlign::Center;
        container.anchorY = LayoutAlign::End;
        container.overrideColor = true;
        container.color[0] = 0.9f;
        container.color[1] = 0.8f;
        container.color[2] = 0.7f;
        container.color[3] = 0.6f;
        container.children = {
            ContainerChild{false, "FireResistIconWidget"},
            ContainerChild{true, "c9"},
            ContainerChild{false, "FireResistTextWidget"},
        };
        return container;
    }

    void expectEqual(const Container &actual, const Container &expected, const std::string &context)
    {
        check(actual.id == expected.id, context + ": id");
        check(actual.name == expected.name, context + ": name");
        check(actual.layout == expected.layout, context + ": layout");
        check(actual.align == expected.align, context + ": align");
        checkNear(actual.gap, expected.gap, context + ": gap");
        checkNear(actual.columnGap, expected.columnGap, context + ": columnGap");
        check(actual.steadyWidth == expected.steadyWidth, context + ": steadyWidth");
        checkNear(actual.position[0], expected.position[0], context + ": position.x");
        checkNear(actual.position[1], expected.position[1], context + ": position.y");
        checkNear(actual.sizeScale, expected.sizeScale, context + ": sizeScale");
        check(actual.anchorX == expected.anchorX, context + ": anchorX");
        check(actual.anchorY == expected.anchorY, context + ": anchorY");
        check(actual.overrideColor == expected.overrideColor, context + ": overrideColor");
        for (int i = 0; i < 4; ++i)
            checkNear(actual.color[i], expected.color[i], context + ": color");

        check(actual.children.size() == expected.children.size(), context + ": child count");
        for (std::size_t i = 0; i < std::min(actual.children.size(), expected.children.size()); ++i)
        {
            check(actual.children[i].id == expected.children[i].id, context + ": child id order");
            check(actual.children[i].isContainer == expected.children[i].isContainer, context + ": child kind");
        }
    }

    void testKeyCoverage()
    {
        std::printf("key coverage\n");

        toml::table table;
        ContainerData::write(populated(), table);

        const std::set<std::string> expected{
            "id", "name", "layout", "align", "gap", "columnGap", "steadyWidth",
            "position", "sizeScale",
            "anchorX", "anchorY", "overrideColor", "color", "children"};

        const auto actual = keysOf(table);
        check(actual == expected, "write emits exactly the expected key set");
        for (const auto &key : actual)
            if (!expected.count(key))
                std::printf("    unexpected: %s (add it to read() and this test)\n", key.c_str());
        for (const auto &key : expected)
            if (!actual.count(key))
                std::printf("    missing: %s\n", key.c_str());
    }

    void testEveryKeyIsRead()
    {
        std::printf("every written key is read back\n");

        const Container source = populated();
        toml::table full;
        ContainerData::write(source, full);

        for (const auto &key : keysOf(full))
        {
            toml::table partial = full;
            partial.erase(key);

            Container fromPartial;
            Container fromFull;
            ContainerData::read(partial, fromPartial);
            ContainerData::read(full, fromFull);

            toml::table a;
            toml::table b;
            ContainerData::write(fromPartial, a);
            ContainerData::write(fromFull, b);

            std::ostringstream left;
            std::ostringstream right;
            left << a;
            right << b;
            check(left.str() != right.str(), "removing '" + key + "' changes the result, so read() consumes it");
        }
    }

    void testForestSurvivesSaveAndLoad()
    {
        std::printf("a whole forest reloads identically\n");
        std::vector<Container> forest;

        Container outer = populated();
        outer.id = "c1";
        outer.name = "Stats";
        outer.layout = LayoutMode::Column;
        outer.children = {ContainerChild{true, "c2"}, ContainerChild{false, "MassTextWidget"}};
        forest.push_back(outer);

        Container inner;
        inner.id = "c2";
        inner.name = "Fire";
        inner.layout = LayoutMode::Row;
        inner.align = LayoutAlign::End;
        inner.anchorX = LayoutAlign::Center;
        inner.gap = 0.004f;
        inner.steadyWidth = true;
        inner.sizeScale = 1.25f;
        inner.position[0] = 0.4f;
        inner.position[1] = 0.6f;
        inner.children = {ContainerChild{false, "FireResistIconWidget"}, ContainerChild{false, "FireResistTextWidget"}};
        forest.push_back(inner);

        Container freeform;
        freeform.id = "c3";
        freeform.name = "Loose";
        freeform.layout = LayoutMode::None;
        forest.push_back(freeform);

        toml::table document;
        ContainerData::writeAll(forest, document);

        std::ostringstream text;
        text << document;

        toml::table reparsed;
        try
        {
            reparsed = toml::parse(text.str());
        }
        catch (const toml::parse_error &e)
        {
            check(false, std::string("re-parse failed: ") + e.description().data());
            return;
        }

        const auto loaded = ContainerData::readAll(reparsed);
        check(loaded.size() == forest.size(), "every container comes back");
        if (loaded.size() != forest.size())
            return;

        for (std::size_t i = 0; i < forest.size(); ++i)
            expectEqual(loaded[i], forest[i], "forest entry " + std::to_string(i));
    }

    void testDefaultContainerIsNeutral()
    {
        std::printf("a fresh container does not move its children\n");

        const Container fresh;
        checkNear(fresh.position[0], 0.0f, "default position x is neutral");
        checkNear(fresh.position[1], 0.0f, "default position y is neutral");
        check(fresh.layout == LayoutMode::None, "a fresh container has no layout");
    }

    void testMissingKeysLeaveDefaults()
    {
        std::printf("absent keys leave values untouched\n");

        const Container source = populated();
        Container container = source;

        const toml::table empty;
        ContainerData::read(empty, container);
        expectEqual(container, source, "reading an empty table");
    }

    void testJunkEntriesAreSkippedNotFatal()
    {
        std::printf("junk entries are skipped, the good ones still load\n");

        auto parsed = toml::parse(R"(
            containers = [ 42, { id = "c1", children = [ 7, { id = "MassTextWidget" } ] } ]
        )");

        const auto loaded = ContainerData::readAll(parsed);
        check(loaded.size() == 1, "the container after a junk array entry still loads");
        if (loaded.size() != 1)
            return;
        check(loaded.front().id == "c1", "and it is the right one");
        check(loaded.front().children.size() == 1, "the child after a junk child entry still loads");
        if (loaded.front().children.empty())
            return;
        check(loaded.front().children.front().id == "MassTextWidget", "and it is the right one");
    }

    void testEmptyIdsAreSkipped()
    {
        std::printf("entries without an id are skipped\n");

        auto parsed = toml::parse(R"(
            containers = [
                { name = "No id" },
                { id = "", name = "Empty id" },
                { id = "c1", children = [ { kind = "widget" }, { id = "" }, { id = "MassTextWidget" } ] },
            ]
        )");

        const auto loaded = ContainerData::readAll(parsed);
        check(loaded.size() == 1, "only the container with an id loads");
        if (loaded.size() != 1)
            return;
        check(loaded.front().id == "c1", "and it is the right one");
        check(loaded.front().children.size() == 1, "only the child with an id loads");
        if (loaded.front().children.size() != 1)
            return;
        check(loaded.front().children.front().id == "MassTextWidget", "and it is the right one");
    }

    void testBadValuesLeaveDefaults()
    {
        std::printf("unknown names and wrong types leave values untouched\n");

        auto parsed = toml::parse(R"(
            layout = "diagonal"
            align = "middle"
            anchorX = ""
            anchorY = "Center"
            gap = "wide"
            steadyWidth = "three"
            sizeScale = true
            position = 4
            color = "red"
            overrideColor = "yes"
            children = "MassTextWidget"
        )");

        const Container source = populated();
        Container container = source;
        ContainerData::read(parsed, container);
        expectEqual(container, source, "reading bad values");
    }

    void testChildrenAreReplacedOnRead()
    {
        std::printf("reading children replaces the old ones\n");

        auto parsed = toml::parse(R"(children = [ { id = "MassTextWidget" } ])");
        Container container = populated();
        ContainerData::read(parsed, container);
        check(container.children.size() == 1 && container.children.front().id == "MassTextWidget",
              "only the child that was read remains");

        ContainerData::read(toml::parse("children = []"), container);
        check(container.children.empty(), "an empty list clears them");
    }

    void testNamesOfValuesOutOfRange()
    {
        std::printf("enum names stay in bounds\n");

        check(ContainerData::layoutName(LayoutMode::None) == "none", "none");
        check(ContainerData::layoutName(LayoutMode::Row) == "row", "row");
        check(ContainerData::layoutName(LayoutMode::Column) == "column", "column");
        check(ContainerData::layoutName(LayoutMode::Table) == "table", "table");
        check(ContainerData::layoutName(static_cast<LayoutMode>(4)) == "none",
              "a layout outside the enum falls back rather than reading past the table");

        check(ContainerData::alignName(LayoutAlign::Start) == "start", "start");
        check(ContainerData::alignName(LayoutAlign::Center) == "center", "center");
        check(ContainerData::alignName(LayoutAlign::End) == "end", "end");
        check(ContainerData::alignName(static_cast<LayoutAlign>(3)) == "start",
              "an alignment outside the enum falls back too");
    }

    void testUnknownChildKindDefaultsToWidget()
    {
        std::printf("unknown child kind defaults to widget\n");

        auto parsed = toml::parse(R"(
            id = "c1"
            children = [ { id = "MassTextWidget" }, { kind = "bogus", id = "MassIconWidget" } ]
        )");

        Container loaded;
        ContainerData::read(parsed, loaded);
        check(loaded.children.size() == 2, "both children load");
        if (loaded.children.size() != 2)
            return;
        check(!loaded.children[0].isContainer, "missing kind means widget");
        check(!loaded.children[1].isContainer, "unrecognised kind means widget");
    }
}

int main()
{
    testKeyCoverage();
    testEveryKeyIsRead();
    testForestSurvivesSaveAndLoad();
    testDefaultContainerIsNeutral();
    testMissingKeysLeaveDefaults();
    testUnknownChildKindDefaultsToWidget();
    testJunkEntriesAreSkippedNotFatal();
    testEmptyIdsAreSkipped();
    testBadValuesLeaveDefaults();
    testChildrenAreReplacedOnRead();
    testNamesOfValuesOutOfRange();

    return report();
}
