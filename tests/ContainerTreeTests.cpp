#include <set>
#include <string>

#include "ContainerTree.h"
#include "TestSupport.h"

using namespace InfoWidgets;
using namespace InfoWidgets::TestSupport;
using Forest = ContainerTree::Forest;

namespace
{
    const Container &at(const Forest &forest, const std::string &id)
    {
        static const Container empty;
        const auto *found = ContainerTree::find(forest, id);
        return found ? *found : empty;
    }

    std::string idsOf(const Forest &forest, const std::string &containerId)
    {
        std::string out;
        for (const auto &child : at(forest, containerId).children)
            out += (child.isContainer ? "[" + child.id + "]" : child.id) + " ";
        return out;
    }

    Forest chain()
    {
        Forest forest;
        forest.push_back(make("outer", LayoutMode::Row, {nested("middle")}));
        forest.push_back(make("middle", LayoutMode::Column, {nested("inner")}));
        forest.push_back(make("inner", LayoutMode::None, {widget("MassTextWidget")}));
        return forest;
    }

    void testParentAndTopLevel()
    {
        std::printf("parents, roots and ancestors\n");

        Forest forest = chain();

        check(ContainerTree::parentOf(forest, "middle", true) == &at(forest, "outer"), "middle's parent is outer");
        check(ContainerTree::parentOf(forest, "MassTextWidget", false) == &at(forest, "inner"),
              "the widget's parent is inner");
        check(ContainerTree::parentOf(forest, "MassTextWidget", true) == nullptr,
              "a widget is not found when asking for a container child");
        check(ContainerTree::parentOf(forest, "inner", false) == nullptr,
              "a container is not found when asking for a widget child");
        check(ContainerTree::parentOf(forest, "outer", true) == nullptr, "a root has no parent");

        check(ContainerTree::isTopLevel(forest, at(forest, "outer")), "outer is top level");
        check(!ContainerTree::isTopLevel(forest, at(forest, "middle")), "middle is not top level");
        check(!ContainerTree::isTopLevel(forest, at(forest, "inner")), "inner is not top level");

        const auto *top = ContainerTree::topLevelAncestorOf(forest, "MassTextWidget");
        check(top == &at(forest, "outer"), "the widget's top level ancestor is outer, not its direct parent");
        check(ContainerTree::topLevelAncestorOf(forest, "LightTextWidget") == nullptr,
              "a free widget has no ancestor");
    }

    void testScale()
    {
        std::printf("size scale multiplies down the chain\n");

        Forest forest = chain();
        ContainerTree::find(forest, "outer")->sizeScale = 2.0f;
        ContainerTree::find(forest, "middle")->sizeScale = 3.0f;
        ContainerTree::find(forest, "inner")->sizeScale = 5.0f;

        checkNear(ContainerTree::scaleOf(forest, at(forest, "outer")), 2.0f, "a root scales by itself only");
        checkNear(ContainerTree::scaleOf(forest, at(forest, "middle")), 6.0f, "middle includes outer");
        checkNear(ContainerTree::scaleOf(forest, at(forest, "inner")), 30.0f, "inner includes the whole chain");

        const auto inherited = ContainerTree::inheritedFor(forest, "MassTextWidget");
        checkNear(inherited.scale, 30.0f, "a widget inherits the scale of its parent chain");
        checkNear(ContainerTree::inheritedFor(forest, "LightTextWidget").scale, 1.0f,
                  "a free widget is not scaled");
    }

    void testTableOf()
    {
        std::printf("only a row directly inside a table is a table row\n");
        const Forest forest{make("table", LayoutMode::Table, {nested("row"), nested("column"), widget("Alone")}),
                            make("row", LayoutMode::Row, {widget("Cell"), nested("deeper")}),
                            make("deeper", LayoutMode::Row, {widget("Deeper")}),
                            make("column", LayoutMode::Column, {widget("Stacked")})};
        check(ContainerTree::tableOf(forest, at(forest, "row")) == &at(forest, "table"), "a row in a table");
        check(!ContainerTree::tableOf(forest, at(forest, "deeper")), "a row in that row");
        check(!ContainerTree::tableOf(forest, at(forest, "column")), "a column in a table");
        check(!ContainerTree::tableOf(forest, at(forest, "table")), "the table itself");
        for (const char *name : {"Cell", "Alone"})
            check(ContainerTree::inheritedFor(forest, name).table == &at(forest, "table"),
                  std::string("the table aligns ") + name);
        for (const char *name : {"Deeper", "Stacked"})
            check(!ContainerTree::inheritedFor(forest, name).table, std::string("but not ") + name);
        check(ContainerTree::inheritedFor(forest, "Alone").positionedBy == &at(forest, "table"), "the table places its items");
    }

    void testCopyGapInside()
    {
        std::printf("copying a gap reaches every container inside, once\n");

        Forest forest = chain();
        forest.push_back(make("unrelated", LayoutMode::Row));
        for (auto &container : forest)
            container.gap = 0.001f;
        ContainerTree::find(forest, "middle")->gap = 0.05f;
        auto &members = ContainerTree::find(forest, "middle")->children;
        members.insert(members.begin(), widget("Before"));

        ContainerTree::copyGapInside(forest, "middle");
        checkNear(at(forest, "inner").gap, 0.05f, "a container inside takes it");
        checkNear(at(forest, "inner").columnGap, 0.05f, "between its columns too");
        checkNear(at(forest, "outer").gap, 0.001f, "the parent does not");
        checkNear(at(forest, "unrelated").gap, 0.001f, "nor an unrelated container");

        ContainerTree::find(forest, "outer")->gap = 0.02f;
        checkNear(at(forest, "inner").gap, 0.05f, "nothing stays linked");
        ContainerTree::copyGapInside(forest, "outer");
        checkNear(at(forest, "middle").gap, 0.02f, "a direct child takes it");
        checkNear(at(forest, "inner").gap, 0.02f, "and so does a grandchild");

        ContainerTree::find(forest, "outer")->sizeScale = 0.5f;
        ContainerTree::find(forest, "middle")->sizeScale = 4.0f;
        ContainerTree::copyGapInside(forest, "outer");
        checkNear(at(forest, "middle").gap * 2.0f, 0.02f * 0.5f, "in a scaled container the drawn gap is what matches");
        checkNear(at(forest, "inner").gap * 2.0f, 0.02f * 0.5f, "at every level");
        ContainerTree::find(forest, "outer")->sizeScale = 0.0f;
        ContainerTree::copyGapInside(forest, "outer");
        checkNear(at(forest, "middle").gap, 0.02f, "a zero scale is not divided by");

        ContainerTree::copyGapInside(forest, "ghost");
        checkNear(at(forest, "outer").gap, 0.02f, "an unknown container changes nothing");
    }

    void testInheritedStyle()
    {
        std::printf("colour inherits, nearest wins\n");

        Forest forest = chain();
        auto &outer = *ContainerTree::find(forest, "outer");
        auto &middle = *ContainerTree::find(forest, "middle");

        check(ContainerTree::inheritedFor(forest, "MassTextWidget").color == nullptr,
              "nothing is inherited until a container overrides");

        outer.overrideColor = true;
        middle.overrideColor = true;

        const auto inherited = ContainerTree::inheritedFor(forest, "MassTextWidget");
        check(inherited.color == &middle, "colour comes from the nearest override, not outer");

        const auto onlyOuter = ContainerTree::inheritedFor(forest, "Free");
        check(onlyOuter.color == nullptr,
              "a widget outside every container inherits nothing");
    }

    void testPositionedBy()
    {
        std::printf("only a flow parent positions a widget\n");

        Forest forest;
        forest.push_back(make("row", LayoutMode::Row, {widget("InRow")}));
        forest.push_back(make("loose", LayoutMode::None, {widget("InLoose")}));

        check(ContainerTree::inheritedFor(forest, "InRow").positionedBy == &at(forest, "row"),
              "a row owns its child's position");
        check(ContainerTree::inheritedFor(forest, "InLoose").positionedBy == nullptr,
              "a layout:none container leaves the position to the widget");
        check(ContainerTree::inheritedFor(forest, "Nowhere").positionedBy == nullptr,
              "a free widget keeps its own position");
    }

    void testWouldCycle()
    {
        std::printf("cycle refusal\n");

        Forest forest = chain();

        check(ContainerTree::wouldCycle(forest, "inner", "inner"), "a container cannot hold itself");
        check(ContainerTree::wouldCycle(forest, "inner", "middle"), "it cannot hold its parent");
        check(ContainerTree::wouldCycle(forest, "inner", "outer"), "nor a distant ancestor");
        check(!ContainerTree::wouldCycle(forest, "outer", "inner"),
              "but a root may hold its own grandchild, which only moves it");

        forest.push_back(make("unrelated", LayoutMode::Row));
        check(!ContainerTree::wouldCycle(forest, "inner", "unrelated"), "an unrelated container is fine");
        check(!ContainerTree::wouldCycle(forest, "ghost", "unrelated"), "an unknown parent cycles nothing");
    }

    void testSizeWhenAdded()
    {
        std::printf("an added widget matches its neighbours\n");

        Forest forest;
        forest.push_back(make("top", LayoutMode::Row, {nested("pair"), nested("fresh"), widget("Hidden")}));
        forest.push_back(make("pair", LayoutMode::Row, {widget("Icon"), widget("Text")}));
        forest.push_back(make("fresh", LayoutMode::Row));
        forest.push_back(make("texts", LayoutMode::Row, {widget("Text2")}));
        forest.push_back(make("empty", LayoutMode::Row));
        forest[0].sizeScale = 0.2f;
        forest[1].sizeScale = 2.0f;
        forest[3].sizeScale = 0.5f;
        forest[4].sizeScale = 0.2f;

        const auto sizeOf = [](const std::string &name) -> std::optional<ContainerTree::WidgetSize> {
            if (name == "Icon")
                return ContainerTree::WidgetSize{0.03f, true};
            if (name == "Text" || name == "Text2")
                return ContainerTree::WidgetSize{0.05f, false};
            return std::nullopt;
        };
        const auto added = [&](const std::string &target, float size, bool icon) {
            return ContainerTree::sizeWhenAdded(forest, target, {size, icon}, sizeOf);
        };

        checkNear(added("pair", 0.9f, false), 0.05f, "a text takes the size of the text next to it");
        checkNear(added("pair", 0.9f, true), 0.03f, "an icon that of the icon");
        checkNear(added("fresh", 0.9f, false), 0.1f, "an empty container looks around, allowing for the scales");
        checkNear(added("top", 0.9f, true), 0.06f, "also inside nested containers");
        checkNear(added("texts", 0.9f, true), 0.035f, "an icon among texts is a little smaller than them");
        checkNear(added("empty", 0.1f, false), 0.1f, "with no neighbours a sensible drawn size is kept");
        checkNear(added("empty", 0.01f, false), 0.1f, "a tiny one becomes readable");
        checkNear(added("", 0.1f, false), 0.02f, "a huge one outside containers is brought down");
        checkNear(added("", 0.025f, false), 0.025f, "a sensible one outside is kept");
        checkNear(added("", 0.9f, true), 0.014f, "an icon outside is a little smaller than a text would be");

        forest.push_back(make("icons", LayoutMode::Row, {widget("Icon")}));
        checkNear(added("icons", 0.9f, false), 0.03f / 0.7f, "a text among icons is a little larger than them");
        forest[4].sizeScale = 0.0f;
        checkNear(added("empty", 0.9f, false), 0.02f, "a zero scale is not divided by");
    }

    void testDetachChild()
    {
        std::printf("detaching a child\n");

        Forest forest;
        forest.push_back(make("a", LayoutMode::Row, {widget("Shared"), nested("Shared")}));
        forest.push_back(make("b", LayoutMode::Row, {nested("Shared"), widget("Other")}));
        forest.push_back(make("Shared", LayoutMode::Row));

        ContainerTree::detachChild(forest, "Shared", true);

        check(idsOf(forest, "a") == "Shared ", "the container entry went, the widget entry with the same id stayed");
        check(idsOf(forest, "b") == "Other ", "every parent is cleaned, not just the first");
        check(ContainerTree::find(forest, "Shared") != nullptr, "detaching does not delete the container");
    }

    void testMoveInto()
    {
        std::printf("moving an item into a container\n");

        Forest forest = chain();
        forest.push_back(make("other", LayoutMode::Row, {widget("First")}));

        check(ContainerTree::moveInto(forest, widget("MassTextWidget"), "other"), "a widget moves");
        check(idsOf(forest, "other") == "First MassTextWidget ", "to the end of the target");
        check(idsOf(forest, "inner").empty(), "and leaves its old container");

        check(ContainerTree::moveInto(forest, widget("Free"), "inner"), "a free widget can be placed");
        check(idsOf(forest, "inner") == "Free ", "and lands in the target");

        check(ContainerTree::moveInto(forest, nested("inner"), "other"), "a container moves with its contents");
        check(idsOf(forest, "middle").empty() && idsOf(forest, "inner") == "Free ", "and keeps them");

        check(!ContainerTree::moveInto(forest, nested("other"), "inner"), "not into its own descendant");
        check(!ContainerTree::moveInto(forest, nested("other"), "other"), "nor into itself");
        check(!ContainerTree::moveInto(forest, widget("First"), "ghost"), "nor into an unknown container");
        check(!ContainerTree::moveInto(forest, widget("First"), "other"), "moving to the same place does nothing");
        check(idsOf(forest, "other") == "First MassTextWidget [inner] ", "refused moves change nothing");
        check(ContainerTree::moveInto(forest, forest[0].children[0], "other"), "the item may be a live child entry");
        check(ContainerTree::parentOf(forest, "middle", true) == &at(forest, "other"), "and still arrives");
    }

    void testMoveKeepingSize()
    {
        std::printf("a move keeps the drawn size\n");

        Forest forest;
        forest.push_back(make("double", LayoutMode::Row, {nested("box"), widget("W")}));
        forest.push_back(make("half", LayoutMode::Row));
        forest.push_back(make("box", LayoutMode::Row));
        forest.push_back(make("zero", LayoutMode::Row));
        forest[0].sizeScale = 2.0f;
        forest[1].sizeScale = 0.5f;
        forest[2].sizeScale = 1.5f;
        forest[3].sizeScale = 0.0f;

        const auto widgetRatio = ContainerTree::moveKeepingSize(forest, widget("W"), "half");
        check(widgetRatio.has_value(), "the widget moves");
        checkNear(widgetRatio.value_or(0.0f), 4.0f, "from double to half needs four times the size");
        checkNear(ContainerTree::moveKeepingSize(forest, widget("Free"), "double").value_or(0.0f), 0.5f,
                  "a free widget starts from a scale of one");

        for (int trip = 0; trip < 3; ++trip)
        {
            ContainerTree::moveKeepingSize(forest, nested("box"), "half");
            checkNear(ContainerTree::scaleOf(forest, at(forest, "box")), 3.0f, "the container is drawn as before");
            ContainerTree::find(forest, "box")->sizeScale = ContainerTree::scaleOf(forest, at(forest, "box"));
            ContainerTree::detachChild(forest, "box", true);
            checkNear(at(forest, "box").sizeScale, 3.0f, "leaving keeps it too");
            ContainerTree::moveKeepingSize(forest, nested("box"), "double");
            checkNear(at(forest, "box").sizeScale, 1.5f, "and a round trip does not add up");
        }

        checkNear(ContainerTree::moveKeepingSize(forest, nested("box"), "zero").value_or(0.0f), 1.0f,
                  "a zero scale is not divided by");
        check(!ContainerTree::moveKeepingSize(forest, nested("double"), "double").has_value(), "a refused move says so");
        checkNear(at(forest, "double").sizeScale, 2.0f, "and changes no scale");
    }

    void testShiftChild()
    {
        std::printf("reordering inside a container\n");

        Forest forest;
        forest.push_back(make("row", LayoutMode::Row, {widget("A"), nested("A"), widget("B")}));
        forest.push_back(make("A", LayoutMode::Row));

        check(!ContainerTree::canShift(forest, widget("A"), -1), "the first item cannot go earlier");
        check(!ContainerTree::canShift(forest, widget("B"), 1), "the last cannot go later");
        check(!ContainerTree::canShift(forest, nested("row"), 1), "a top level container has no order");

        check(ContainerTree::shiftChild(forest, nested("A"), 1), "the middle one moves");
        check(idsOf(forest, "row") == "A B [A] ", "and swaps with the next, not with its namesake");
        check(ContainerTree::shiftChild(forest, widget("B"), -1), "earlier works too");
        check(idsOf(forest, "row") == "B A [A] ", "one step at a time");
        check(!ContainerTree::shiftChild(forest, widget("B"), -1), "a move past the edge is refused");
        check(idsOf(forest, "row") == "B A [A] ", "and changes nothing");
    }

    void testSiblingsShiftedByUngroup()
    {
        std::printf("how many siblings an ungroup disturbs\n");

        Forest forest;
        forest.push_back(make("row", LayoutMode::Row, {nested("victim"), widget("A"), widget("B")}));
        forest.push_back(make("loose", LayoutMode::None, {nested("spared")}));
        forest.push_back(make("victim", LayoutMode::Row));
        forest.push_back(make("spared", LayoutMode::Row));
        forest.push_back(make("orphan", LayoutMode::Row));

        check(ContainerTree::siblingsShiftedByUngroup(forest, "victim") == 2,
              "a flow parent closes up over its other two children");
        check(ContainerTree::siblingsShiftedByUngroup(forest, "spared") == 0,
              "a layout:none parent moves nobody");
        check(ContainerTree::siblingsShiftedByUngroup(forest, "orphan") == 0, "a root has no siblings to move");
        check(ContainerTree::siblingsShiftedByUngroup(forest, "ghost") == 0, "an unknown container moves nobody");
    }

    bool isForest(const Forest &forest)
    {
        std::set<std::string> ids;
        for (const auto &container : forest)
            if (!ids.insert(container.id).second)
                return false;

        std::set<std::string> claimedContainers;
        std::set<std::string> claimedWidgets;
        for (const auto &container : forest)
            for (const auto &child : container.children)
            {
                if (child.id.empty())
                    return false;
                if (child.isContainer)
                {
                    if (!ContainerTree::find(forest, child.id) || !claimedContainers.insert(child.id).second)
                        return false;
                }
                else if (!claimedWidgets.insert(child.id).second)
                {
                    return false;
                }
            }

        for (const auto &container : forest)
        {
            std::set<std::string> seen;
            const Container *current = &container;
            while (current)
            {
                if (!seen.insert(current->id).second)
                    return false;
                current = ContainerTree::parentOf(forest, current->id, true);
            }
        }
        return true;
    }

    void testSanitizeLeavesAGoodForestAlone()
    {
        std::printf("sanitize is a no-op on a tree\n");

        Forest forest = chain();
        forest.push_back(make("sibling", LayoutMode::Row, {widget("LightTextWidget")}));
        const Forest before = forest;

        check(!ContainerTree::sanitize(forest), "nothing is dropped");
        check(forest.size() == before.size(), "no container is removed");
        for (const auto &container : before)
            check(idsOf(forest, container.id) == idsOf(before, container.id),
                  "children of '" + container.id + "' keep their order");
    }

    void testSanitizeBreaksCyclesBelowTheRoot()
    {
        std::printf("sanitize breaks a cycle that no root is part of\n");

        Forest forest;
        forest.push_back(make("root", LayoutMode::Row, {nested("a")}));
        forest.push_back(make("a", LayoutMode::Row, {nested("b")}));
        forest.push_back(make("b", LayoutMode::Row, {nested("a")}));

        check(ContainerTree::sanitize(forest), "the bad edge is reported");
        check(isForest(forest), "what is left is a forest");
        check(idsOf(forest, "root") == "[a] ", "the root keeps its child");
        check(idsOf(forest, "a") == "[b] ", "a keeps its child");
        check(idsOf(forest, "b").empty(), "the edge back to a is the one dropped");
    }

    void testSanitizeBreaksACycleThroughTheRoot()
    {
        std::printf("sanitize breaks a cycle that swallows the root\n");

        Forest forest;
        forest.push_back(make("root", LayoutMode::Row, {nested("a")}));
        forest.push_back(make("a", LayoutMode::Row, {nested("b")}));
        forest.push_back(make("b", LayoutMode::Row, {nested("root")}));

        check(ContainerTree::sanitize(forest), "the closing edge is reported");
        check(isForest(forest), "what is left is a forest");
        check(idsOf(forest, "b").empty(), "the edge back to the root is dropped");
        check(ContainerTree::isTopLevel(forest, at(forest, "root")), "the root is a root again");
        check(ContainerTree::topLevelAncestorOf(forest, "nothing") == nullptr, "and the walk terminates");
    }

    void testSanitizeDropsBadChildren()
    {
        std::printf("sanitize drops entries that cannot be part of a tree\n");

        Forest forest;
        forest.push_back(make("self", LayoutMode::Row, {nested("self"), widget("Keep")}));
        forest.push_back(make("dangling", LayoutMode::Row, {nested("c99"), widget("Also")}));
        forest.push_back(make("first", LayoutMode::Row, {nested("prize"), widget("Twice")}));
        forest.push_back(make("second", LayoutMode::Row, {nested("prize"), widget("Twice")}));
        forest.push_back(make("prize", LayoutMode::Row, {ContainerChild{false, ""}}));

        check(ContainerTree::sanitize(forest), "entries are dropped");
        check(isForest(forest), "the result is a forest");
        check(idsOf(forest, "self") == "Keep ", "a self reference goes, the good sibling stays");
        check(idsOf(forest, "dangling") == "Also ", "a reference to a container that does not exist goes");
        check(idsOf(forest, "first") == "[prize] Twice ", "the first claim on a shared child wins");
        check(idsOf(forest, "second").empty(), "the second claim on both the container and the widget goes");
        check(idsOf(forest, "prize").empty(), "an empty id goes");
    }

    void testSanitizeDropsDuplicateContainers()
    {
        std::printf("sanitize keeps one container per id\n");

        Forest forest;
        forest.push_back(make("c1", LayoutMode::Row, {widget("Kept")}));
        forest.push_back(make("c1", LayoutMode::Column, {widget("Lost")}));
        forest.push_back(make("", LayoutMode::Row));
        forest.push_back(make("c2", LayoutMode::Row, {widget("Later")}));

        check(ContainerTree::sanitize(forest), "duplicates are reported");
        check(forest.size() == 2, "the duplicate and the nameless one go, the rest stay");
        if (forest.size() != 2)
            return;
        check(forest.front().layout == LayoutMode::Row, "the first of the two c1s is the one kept");
        check(idsOf(forest, "c1") == "Kept ", "with its own children");
        check(idsOf(forest, "c2") == "Later ", "a good container after a dropped one survives");
    }

    void testNextIdAfter()
    {
        std::printf("next container id\n");

        check(ContainerTree::nextIdAfter({}) == 1, "an empty forest starts at 1");

        Forest forest;
        forest.push_back(make("c1", LayoutMode::Row));
        forest.push_back(make("c7", LayoutMode::Row));
        forest.push_back(make("c3", LayoutMode::Row));
        check(ContainerTree::nextIdAfter(forest) == 8, "one past the highest, not one past the last");

        Forest mixed;
        mixed.push_back(make("imported-food", LayoutMode::Row));
        mixed.push_back(make("c2x", LayoutMode::Row));
        mixed.push_back(make("x9", LayoutMode::Row));
        mixed.push_back(make("c", LayoutMode::Row));
        mixed.push_back(make("c7", LayoutMode::Row));
        mixed.push_back(make("c99999999999", LayoutMode::Row));
        check(ContainerTree::nextIdAfter(mixed) == 8, "ids that are not cN are skipped, not fatal");
    }
}

int main()
{
    testParentAndTopLevel();
    testScale();
    testTableOf();
    testCopyGapInside();
    testInheritedStyle();
    testPositionedBy();
    testWouldCycle();
    testSizeWhenAdded();
    testDetachChild();
    testMoveInto();
    testMoveKeepingSize();
    testShiftChild();
    testSiblingsShiftedByUngroup();
    testSanitizeLeavesAGoodForestAlone();
    testSanitizeBreaksCyclesBelowTheRoot();
    testSanitizeBreaksACycleThroughTheRoot();
    testSanitizeDropsBadChildren();
    testSanitizeDropsDuplicateContainers();
    testNextIdAfter();

    return report();
}
