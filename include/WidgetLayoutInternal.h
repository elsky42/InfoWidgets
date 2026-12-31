#pragma once

#include <unordered_set>

#include "ContainerExport.h"
#include "ContainerTree.h"
#include "WidgetLayout.h"

namespace InfoWidgets::WidgetLayout::detail
{
    const ContainerChild &selection();
    bool &showBounds();

    std::vector<Container> &containers();
    const std::vector<Widget *> &widgetsByDisplayName();

    Widget *findWidget(const std::string &name);
    std::string displayNameOf(const std::string &widgetName);

    bool isOnHud(const std::string &widgetName);
    std::vector<std::string> outsideWidgets();

    std::string addContainer(const std::string &targetId);
    void addWidget(const std::string &widgetName, const std::string &targetId);
    void removeWidget(const std::string &widgetName);
    void moveItem(const ContainerChild &item, const std::string &targetId);
    void freezeContents(const std::string &containerId);
    void ungroupContainer(const std::string &id);

    ContainerExport::Bundle exportContainer(const std::string &id);
    std::string importContainer(const ContainerExport::Bundle &bundle, const std::string &targetId);

    void markOverlayActive();
    std::unordered_set<std::string> containersWithOffScreenContent();
    void bringOnScreen(const std::string &containerId);
}
