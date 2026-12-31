#pragma once

#include <initializer_list>
#include <string>

#include "ContainerTree.h"

namespace InfoWidgets
{
    struct ConfigContext
    {
        ContainerTree::Inherited inherited;
        const Container *parent{nullptr};
        std::string openContainer;
    };

    namespace ConfigUi
    {
        void section(const char *title);
        void label(const char *text);
        void hint(const std::string &text, bool wrap = true);
        void setByContainer(const std::string &text, const Container &container, ConfigContext &context);

        bool checkbox(const char *name, bool *value);
        bool swatch(float *rgba);
        bool color(const char *name, float *rgba);
        bool percent(const char *name, float *fraction, float speed, float minimum, float maximum);
        bool drawnPercent(const char *name, float *value, float scale, float speed, float minimum, float maximum);
        bool segments(int &selected, std::initializer_list<const char *> options);
        bool choice(const char *name, int &selected, std::initializer_list<const char *> options);

        void rightAligned(float width);
        void continueLine(const char *nextButton, float lineStart, float spacing = -1.0f);
        float buttonWidth(const char *text);
    }
}
