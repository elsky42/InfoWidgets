#pragma once

#include <toml++/toml.hpp>

namespace InfoWidgets
{
    struct OutlineStyle
    {
        float color[4]{0.0f, 0.0f, 0.0f, 1.0f};
        int size{1};

        bool operator==(const OutlineStyle &) const = default;

        static OutlineStyle read(const toml::table &root);
        void write(toml::table &root) const;
    };

    OutlineStyle &outlineStyle();
}
