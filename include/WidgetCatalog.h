#pragma once

#include <string>
#include <vector>

namespace InfoWidgets::WidgetCatalog
{
    struct Entry
    {
        std::string id;
        std::string displayName;
        bool isIcon{false};
    };

    struct Stat
    {
        std::string name;
        std::string iconId;
        std::string textId;
    };

    std::string statNameOf(const std::string &displayName);
    std::vector<Stat> groupByStat(const std::vector<Entry> &entries);

    std::string placeNote(const Stat &stat, const std::string &iconPlace, const std::string &textPlace);

    bool matches(const std::string &text, const std::string &filter);
}
