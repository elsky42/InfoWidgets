#include <string>

#include "OutlineStyle.h"
#include "TestSupport.h"

using namespace InfoWidgets;
using namespace InfoWidgets::TestSupport;

namespace
{
    void testDefaults()
    {
        std::printf("without any setting the outline is a thin black line\n");
        const auto style = OutlineStyle::read(toml::table{});
        check(style == OutlineStyle{}, "defaults");
        check(style.size == 1 && style.color[0] == 0.0f && style.color[3] == 1.0f, "one pixel, opaque black");
    }

    void testMostCommonWidgetStyleIsTakenOver()
    {
        std::printf("an old file hands over the outline most visible widgets use\n");
        const auto root = toml::parse(R"(
            [AWidget]
            enabled = true
            outlineSize = 5
            [BWidget]
            enabled = true
            outlineSize = 2
            outlineColor = { r = 0.5, g = 0.25, b = 0.0, a = 1.0 }
            [CWidget]
            enabled = true
            outlineSize = 2
            outlineColor = { r = 0.5, g = 0.25, b = 0.0, a = 1.0 }
            [DWidget]
            enabled = false
            outlineSize = 7
            [EWidget]
            enabled = false
            outlineSize = 7
            [FWidget]
            enabled = false
            outlineSize = 7
            [General]
            toggleKey = 3
        )");
        const auto style = OutlineStyle::read(root);
        check(style.size == 2, "the majority size wins, hidden widgets do not count");
        check(style.color[0] == 0.5f && style.color[1] == 0.25f, "with its color");
    }

    void testRoundTrip()
    {
        std::printf("a saved outline is read back and beats the old settings\n");
        auto root = toml::parse(R"(
            [AWidget]
            enabled = true
            outlineSize = 5
            [General]
            toggleKey = 3
        )");
        OutlineStyle style;
        style.size = 3;
        style.color[0] = 0.75f;
        style.color[3] = 0.5f;
        style.write(root);
        check(OutlineStyle::read(root) == style, "same outline");
        check(root["General"]["toggleKey"].value_or(0) == 3, "other general settings are kept");

        toml::table empty;
        style.write(empty);
        check(OutlineStyle::read(empty) == style, "also into an empty file");
    }
}

int main()
{
    testDefaults();
    testMostCommonWidgetStyleIsTakenOver();
    testRoundTrip();

    return report();
}
