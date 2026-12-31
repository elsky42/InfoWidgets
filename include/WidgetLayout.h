#pragma once

#include <string>
#include <vector>

#include "Widget.h"
#include "WidgetContainer.h"

namespace InfoWidgets::WidgetLayout
{
    void setWidgets(const std::vector<Widget *> &widgets);

    void configure(const toml::table &root);
    void saveConfig(toml::table &root);
    bool renderConfig(float footerHeight);
    std::string takeMessage();

    void renderOverlay();

    void markDirty();
    void recomposeIfDirty();
}
