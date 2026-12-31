#include "OutlineStyle.h"

#include <utility>
#include <vector>

namespace InfoWidgets
{
    namespace
    {
        constexpr const char *channels[]{"r", "g", "b", "a"};

        OutlineStyle styleFrom(const toml::table *color, const toml::node_view<const toml::node> &size)
        {
            OutlineStyle style;
            if (color)
                for (int i = 0; i < 4; ++i)
                    style.color[i] = (*color)[channels[i]].value_or(style.color[i]);
            style.size = size.value_or(style.size);
            return style;
        }

        OutlineStyle mostCommonWidgetStyle(const toml::table &root)
        {
            std::vector<std::pair<OutlineStyle, int>> counts;
            for (const auto &[key, node] : root)
            {
                const auto *section = node.as_table();
                if (!section || !(*section)["enabled"].value_or(false) || !section->contains("outlineSize"))
                    continue;

                const auto style = styleFrom(section->get_as<toml::table>("outlineColor"), (*section)["outlineSize"]);
                bool counted = false;
                for (auto &[known, count] : counts)
                    if (known == style)
                    {
                        ++count;
                        counted = true;
                    }
                if (!counted)
                    counts.emplace_back(style, 1);
            }

            OutlineStyle best;
            int most = 0;
            for (const auto &[style, count] : counts)
                if (count > most)
                {
                    best = style;
                    most = count;
                }
            return best;
        }
    }

    OutlineStyle OutlineStyle::read(const toml::table &root)
    {
        const auto *outline = root.at_path("General.outline").as_table();
        if (!outline)
            return mostCommonWidgetStyle(root);
        return styleFrom(outline->get_as<toml::table>("color"), (*outline)["size"]);
    }

    void OutlineStyle::write(toml::table &root) const
    {
        toml::table rgba;
        for (int i = 0; i < 4; ++i)
            rgba.insert_or_assign(channels[i], color[i]);

        toml::table outline;
        outline.insert_or_assign("size", size);
        outline.insert_or_assign("color", std::move(rgba));

        if (!root["General"].is_table())
            root.insert_or_assign("General", toml::table{});
        root["General"].as_table()->insert_or_assign("outline", std::move(outline));
    }

    OutlineStyle &outlineStyle()
    {
        static OutlineStyle style;
        return style;
    }
}
