#include <string>

#include "WidgetCatalog.h"
#include "TestSupport.h"

using namespace InfoWidgets::WidgetCatalog;
using namespace InfoWidgets::TestSupport;

namespace
{
    void testStatNames()
    {
        std::printf("stat names drop the widget kind\n");

        check(statNameOf("Fire Resist Icon") == "Fire Resist", "icon");
        check(statNameOf("Fire Resist Text") == "Fire Resist", "text");
        check(statNameOf("Icon Text") == "Icon", "only the last word goes");
        check(statNameOf("Textual") == "Textual", "a name that only starts alike is kept");
        check(statNameOf(" Icon") == " Icon", "a bare suffix is kept");
        check(statNameOf("").empty(), "an empty name stays empty");
    }

    void testGrouping()
    {
        std::printf("icon and text of one stat are grouped\n");

        const auto stats = groupByStat({
            {"SleepIconWidget", "Sleep Icon", true},
            {"MassTextWidget", "Mass Text", false},
            {"MassIconWidget", "Mass Icon", true},
            {"DrinkTextWidget", "Drink Text", false},
        });

        check(stats.size() == 3, "one entry per stat");
        if (stats.size() != 3)
            return;
        check(stats[0].name == "Drink" && stats[1].name == "Mass" && stats[2].name == "Sleep", "sorted by name");
        check(stats[1].iconId == "MassIconWidget" && stats[1].textId == "MassTextWidget", "a pair has both");
        check(stats[0].iconId.empty() && stats[0].textId == "DrinkTextWidget", "text only");
        check(stats[2].textId.empty() && stats[2].iconId == "SleepIconWidget", "icon only");
        check(groupByStat({}).empty(), "no widgets, no stats");
    }

    void testMatches()
    {
        std::printf("find ignores case\n");

        check(matches("Fire Resist Icon", "RESIST"), "in the middle, any case");
        check(matches("Fire", "Fire"), "whole name");
        check(matches("Fire", ""), "an empty filter matches everything");
        check(matches("", ""), "even an empty name");
        check(!matches("Fire", "Frost"), "no match");
        check(!matches("Fire", "Fire Resist"), "a longer filter does not match");
    }
}

int main()
{
    testStatNames();
    testGrouping();
    testMatches();

    return report();
}
