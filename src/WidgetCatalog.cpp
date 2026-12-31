#include "WidgetCatalog.h"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace InfoWidgets::WidgetCatalog
{
    std::string statNameOf(const std::string &displayName)
    {
        for (const std::string_view suffix : {std::string_view{" Icon"}, std::string_view{" Text"}})
            if (displayName.size() > suffix.size() && displayName.ends_with(suffix))
                return displayName.substr(0, displayName.size() - suffix.size());
        return displayName;
    }

    std::vector<Stat> groupByStat(const std::vector<Entry> &entries)
    {
        std::vector<Stat> stats;
        for (const auto &entry : entries)
        {
            const std::string name = statNameOf(entry.displayName);
            auto found = std::find_if(stats.begin(), stats.end(), [&](const Stat &stat) { return stat.name == name; });
            if (found == stats.end())
                found = stats.insert(stats.end(), Stat{name, {}, {}});
            (entry.isIcon ? found->iconId : found->textId) = entry.id;
        }
        std::sort(stats.begin(), stats.end(), [](const Stat &a, const Stat &b) { return a.name < b.name; });
        return stats;
    }

    std::string placeNote(const Stat &stat, const std::string &iconPlace, const std::string &textPlace)
    {
        if (iconPlace == textPlace || stat.iconId.empty() || stat.textId.empty())
            return iconPlace.empty() ? textPlace : iconPlace;
        const std::string icon = iconPlace.empty() ? "" : "icon " + iconPlace;
        const std::string text = textPlace.empty() ? "" : "text " + textPlace;
        return icon + (icon.empty() || text.empty() ? "" : ", ") + text;
    }

    bool matches(const std::string &text, const std::string &filter)
    {
        const auto same = [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); };
        return std::search(text.begin(), text.end(), filter.begin(), filter.end(), same) != text.end() || filter.empty();
    }
}
