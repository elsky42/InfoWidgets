#pragma once

#include <string>
#include <vector>

#include "Toml.h"

namespace InfoWidgets
{
    constexpr float kDefaultGap = 0.008f;

    enum class LayoutMode
    {
        None = 0,
        Row,
        Column,
        Table
    };

    enum class LayoutAlign
    {
        Start = 0,
        Center,
        End
    };

    struct LayoutRect
    {
        float x{0.0f};
        float y{0.0f};
        float width{0.0f};
        float height{0.0f};
    };

    struct WidgetMetrics
    {
        float width{0.0f};
        float inkTop{0.0f};
        float inkHeight{0.0f};
    };

    struct ContainerChild
    {
        bool isContainer{false};
        std::string id;

        bool operator==(const ContainerChild &) const = default;
    };

    struct Container
    {
        std::string id;
        std::string name;

        LayoutMode layout{LayoutMode::None};
        LayoutAlign align{LayoutAlign::Center};
        float gap{kDefaultGap};
        float columnGap{kDefaultGap};
        bool steadyWidth{false};

        float position[2]{0.0f, 0.0f};
        LayoutAlign anchorX{LayoutAlign::Start};
        LayoutAlign anchorY{LayoutAlign::Start};
        float sizeScale{1.0f};

        bool overrideColor{false};
        float color[4]{1.0f, 1.0f, 1.0f, 1.0f};

        std::vector<ContainerChild> children;
    };

    namespace ContainerData
    {
        std::vector<Container> readAll(const toml::table &root);
        void writeAll(const std::vector<Container> &containers, toml::table &root);

        void read(const toml::table &table, Container &container);
        void write(const Container &container, toml::table &table);

        std::string cleanName(const std::string &text);

        std::string_view layoutName(LayoutMode mode);
        std::string_view alignName(LayoutAlign align);
    }
}
