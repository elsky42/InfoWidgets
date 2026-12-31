#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "ContainerTree.h"
#include "WidgetGeometry.h"

namespace InfoWidgets::ContainerExport
{
    struct Bundle
    {
        ContainerTree::Forest containers;
        toml::table widgets;
    };

    struct File
    {
        std::string name;
        std::optional<Bundle> bundle;
    };

    std::vector<std::string> widgetsIn(const Bundle &bundle);
    std::string nameOf(const Bundle &bundle);

    ContainerTree::Forest pick(ContainerTree::Forest containers, const std::string &id,
                               const WidgetGeometry::RectsByName &boxes, float screenWidth, float screenHeight);
    std::string graft(ContainerTree::Forest &containers, const Bundle &bundle, const std::string &targetId,
                      int &nextId);

    toml::table write(const Bundle &bundle);
    std::optional<Bundle> read(const toml::table &root);
    std::string format(const Bundle &bundle);
    std::optional<Bundle> parse(const std::string &text);

    std::string fileNameFor(const std::string &containerName);
    bool exists(const std::filesystem::path &folder, const std::string &name);
    bool save(const std::filesystem::path &folder, const std::string &name, const Bundle &bundle);
    std::vector<File> list(const std::filesystem::path &folder);
}
