#include "WidgetContainer.h"

#include <algorithm>
#include <iterator>
#include <string_view>

namespace InfoWidgets::ContainerData
{
    void read(const toml::table &table, Container &container);
    void write(const Container &container, toml::table &table);

    namespace
    {
        constexpr std::string_view layoutNames[]{"none", "row", "column"};
        constexpr std::string_view alignNames[]{"start", "center", "end"};

        template <class Enum, std::size_t N>
        Enum fromName(const std::string &name, const std::string_view (&names)[N], Enum fallback)
        {
            const auto *found = std::find(std::begin(names), std::end(names), name);
            return found == std::end(names) ? fallback : static_cast<Enum>(found - std::begin(names));
        }
    }

    std::string_view layoutName(LayoutMode mode)
    {
        const auto index = static_cast<std::size_t>(mode);
        return index < std::size(layoutNames) ? layoutNames[index] : layoutNames[0];
    }

    std::string_view alignName(LayoutAlign align)
    {
        const auto index = static_cast<std::size_t>(align);
        return index < std::size(alignNames) ? alignNames[index] : alignNames[0];
    }

    std::vector<Container> readAll(const toml::table &root)
    {
        std::vector<Container> containers;
        if (const auto *array = root.get_as<toml::array>("containers"))
        {
            for (const auto &node : *array)
            {
                const auto *table = node.as_table();
                if (!table)
                    continue;

                Container container;
                read(*table, container);
                if (!container.id.empty())
                    containers.push_back(std::move(container));
            }
        }
        return containers;
    }

    void writeAll(const std::vector<Container> &containers, toml::table &root)
    {
        toml::array array;
        for (const auto &container : containers)
        {
            toml::table table;
            write(container, table);
            array.push_back(std::move(table));
        }
        root.insert_or_assign("containers", std::move(array));
    }

    void read(const toml::table &table, Container &container)
    {
        container.id = table["id"].value_or(container.id);
        container.name = table["name"].value_or(container.name);

        if (auto value = table["layout"].value<std::string>())
            container.layout = fromName(*value, layoutNames, container.layout);
        if (auto value = table["align"].value<std::string>())
            container.align = fromName(*value, alignNames, container.align);

        container.gap = table["gap"].value_or(container.gap);
        container.steadyWidth = table["steadyWidth"].value_or(container.steadyWidth);
        container.sizeScale = table["sizeScale"].value_or(container.sizeScale);

        if (const auto *position = table.get_as<toml::table>("position"))
        {
            container.position[0] = (*position)["x"].value_or(container.position[0]);
            container.position[1] = (*position)["y"].value_or(container.position[1]);
        }

        if (auto value = table["anchorX"].value<std::string>())
            container.anchorX = fromName(*value, alignNames, container.anchorX);
        if (auto value = table["anchorY"].value<std::string>())
            container.anchorY = fromName(*value, alignNames, container.anchorY);

        container.overrideColor = table["overrideColor"].value_or(container.overrideColor);
        if (const auto *color = table.get_as<toml::table>("color"))
        {
            container.color[0] = (*color)["r"].value_or(container.color[0]);
            container.color[1] = (*color)["g"].value_or(container.color[1]);
            container.color[2] = (*color)["b"].value_or(container.color[2]);
            container.color[3] = (*color)["a"].value_or(container.color[3]);
        }
        if (const auto *children = table.get_as<toml::array>("children"))
        {
            container.children.clear();
            for (const auto &node : *children)
            {
                const auto *entry = node.as_table();
                if (!entry)
                    continue;

                ContainerChild child;
                child.id = (*entry)["id"].value_or(std::string{});
                child.isContainer = (*entry)["kind"].value_or(std::string{"widget"}) == "container";
                if (!child.id.empty())
                    container.children.push_back(std::move(child));
            }
        }
    }

    void write(const Container &container, toml::table &table)
    {
        table.insert_or_assign("id", container.id);
        table.insert_or_assign("name", container.name);
        table.insert_or_assign("layout", std::string(layoutName(container.layout)));
        table.insert_or_assign("align", std::string(alignName(container.align)));
        table.insert_or_assign("gap", container.gap);
        table.insert_or_assign("steadyWidth", container.steadyWidth);
        table.insert_or_assign("sizeScale", container.sizeScale);

        toml::table position;
        position.insert_or_assign("x", container.position[0]);
        position.insert_or_assign("y", container.position[1]);
        table.insert_or_assign("position", std::move(position));

        table.insert_or_assign("anchorX", std::string(alignName(container.anchorX)));
        table.insert_or_assign("anchorY", std::string(alignName(container.anchorY)));

        table.insert_or_assign("overrideColor", container.overrideColor);
        toml::table main;
        main.insert_or_assign("r", container.color[0]);
        main.insert_or_assign("g", container.color[1]);
        main.insert_or_assign("b", container.color[2]);
        main.insert_or_assign("a", container.color[3]);
        table.insert_or_assign("color", std::move(main));


        toml::array children;
        for (const auto &child : container.children)
        {
            toml::table entry;
            entry.insert_or_assign("kind", std::string(child.isContainer ? "container" : "widget"));
            entry.insert_or_assign("id", child.id);
            children.push_back(std::move(entry));
        }
        table.insert_or_assign("children", std::move(children));
    }
}
