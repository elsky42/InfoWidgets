#include "ContainerExport.h"
#include "SafeFile.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <sstream>
#include <string_view>
#include <unordered_map>

namespace InfoWidgets::ContainerExport
{
    namespace
    {
        constexpr int kFormat = 1;
        constexpr std::size_t kMaxFileBytes = 1024 * 1024;
        constexpr std::size_t kMaxContainers = 200;
        constexpr std::size_t kMaxNesting = 16;
        constexpr std::size_t kMaxTextBytes = 256;
        constexpr double kMaxNumber = 1000.0;
        constexpr float kMaxDrawnSize = 1.0f;

        std::filesystem::path pathOf(const std::filesystem::path &folder, const std::string &name)
        {
            const std::string safe = fileNameFor(name);
            return folder / std::filesystem::path(std::u8string(safe.begin(), safe.end()) + u8".toml");
        }

        std::string upper(std::string text)
        {
            for (char &c : text)
                if (c >= 'a' && c <= 'z')
                    c = static_cast<char>(c - 'a' + 'A');
            return text;
        }

        bool isReserved(const std::string &name)
        {
            const std::string device = upper(name);
            if (device == "CON" || device == "PRN" || device == "AUX" || device == "NUL")
                return true;
            if (!device.starts_with("COM") && !device.starts_with("LPT"))
                return false;
            const std::string port = device.substr(3);
            return (port.size() == 1 && port[0] >= '0' && port[0] <= '9') || port == "\xC2\xB9" ||
                   port == "\xC2\xB2" || port == "\xC2\xB3";
        }

        bool isAllowedInFileName(char c)
        {
            return static_cast<unsigned char>(c) >= 0x80 || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                   (c >= '0' && c <= '9') || std::string_view(" -_()+,&'").find(c) != std::string_view::npos;
        }

        bool hasSaneValues(const toml::node &node)
        {
            if (const auto *table = node.as_table())
                return std::all_of(table->begin(), table->end(),
                                   [](const auto &entry) { return hasSaneValues(entry.second); });
            if (const auto *array = node.as_array())
                return std::all_of(array->begin(), array->end(), [](const auto &entry) { return hasSaneValues(entry); });
            if (const auto *text = node.as_string())
                return text->get().size() <= kMaxTextBytes;
            if (node.is_number())
                return std::fabs(node.value_or(kMaxNumber + 1.0)) <= kMaxNumber;
            return true;
        }

        bool hasSaneSizes(const Bundle &bundle)
        {
            for (const auto &container : bundle.containers)
            {
                const float scale = ContainerTree::scaleOf(bundle.containers, container);
                if (!(container.sizeScale > 0.0f) || !(scale > 0.0f && scale <= kMaxNumber))
                    return false;
                for (const auto &child : container.children)
                {
                    if (child.isContainer)
                        continue;
                    const auto &settings = *bundle.widgets.get_as<toml::table>(child.id);
                    const float drawn = settings["size"].value_or(0.0f) * scale;
                    if (!(drawn >= 0.0f && drawn <= kMaxDrawnSize))
                        return false;
                }
            }
            return true;
        }

        bool isTooDeep(const ContainerTree::Forest &containers, const Container &container)
        {
            std::size_t depth = 0;
            for (const auto *at = &container; at; at = ContainerTree::parentOf(containers, at->id, true))
                if (++depth > kMaxNesting)
                    return true;
            return false;
        }

        void collect(const ContainerTree::Forest &containers, const std::string &id, ContainerTree::Forest &picked)
        {
            const auto *container = ContainerTree::find(containers, id);
            if (!container)
                return;
            picked.push_back(*container);
            for (const auto &child : container->children)
                if (child.isContainer)
                    collect(containers, child.id, picked);
        }

        bool isPlainText(std::string_view text)
        {
            return std::all_of(text.begin(), text.end(), [](char c) {
                return (c >= ' ' && c < 0x7F) || c == '\n' || c == '\r' || c == '\t';
            });
        }

        std::optional<Bundle> readFile(const std::filesystem::path &path)
        {
            try
            {
                std::ifstream file(path, std::ios::binary);
                std::string text(kMaxFileBytes + 1, '\0');
                file.read(text.data(), static_cast<std::streamsize>(text.size()));
                text.resize(static_cast<std::size_t>(file.gcount()));
                return parse(text);
            }
            catch (const std::exception &)
            {
                return std::nullopt;
            }
        }
    }

    std::vector<std::string> widgetsIn(const Bundle &bundle)
    {
        std::vector<std::string> names;
        for (const auto &container : bundle.containers)
            for (const auto &child : container.children)
                if (!child.isContainer)
                    names.push_back(child.id);
        return names;
    }

    std::string nameOf(const Bundle &bundle)
    {
        return bundle.containers.empty() ? std::string{} : bundle.containers.front().name;
    }

    ContainerTree::Forest pick(ContainerTree::Forest containers, const std::string &id,
                               const WidgetGeometry::RectsByName &boxes, float screenWidth, float screenHeight)
    {
        WidgetGeometry::releaseContainer(containers, id, boxes, screenWidth, screenHeight);
        ContainerTree::Forest picked;
        collect(containers, id, picked);
        return picked;
    }

    std::string graft(ContainerTree::Forest &containers, const Bundle &bundle, const std::string &targetId,
                      int &nextId)
    {
        if (bundle.containers.empty())
            return {};

        for (const auto &name : widgetsIn(bundle))
            ContainerTree::detachChild(containers, name, false);

        std::unordered_map<std::string, std::string> ids;
        for (const auto &container : bundle.containers)
            ids[container.id] = "c" + std::to_string(nextId++);

        for (Container container : bundle.containers)
        {
            container.id = ids.at(container.id);
            for (auto &child : container.children)
                if (child.isContainer)
                    child.id = ids.at(child.id);
            containers.push_back(std::move(container));
        }

        const std::string root = ids.at(bundle.containers.front().id);
        ContainerTree::moveKeepingSize(containers, {true, root}, targetId);
        return root;
    }

    toml::table write(const Bundle &bundle)
    {
        toml::table root;
        root.insert_or_assign("format", kFormat);
        ContainerData::writeAll(bundle.containers, root);
        root.insert_or_assign("widgets", bundle.widgets);
        return root;
    }

    std::optional<Bundle> read(const toml::table &root)
    {
        if (root["format"].value_or(0) != kFormat || !hasSaneValues(root))
            return std::nullopt;

        Bundle bundle;
        bundle.containers = ContainerData::readAll(root);
        if (bundle.containers.size() > kMaxContainers || ContainerTree::sanitize(bundle.containers))
            return std::nullopt;

        const auto isRoot = [&](const Container &container) {
            return ContainerTree::isTopLevel(bundle.containers, container);
        };
        if (std::any_of(bundle.containers.begin(), bundle.containers.end(),
                        [&](const Container &container) { return isTooDeep(bundle.containers, container); }))
            return std::nullopt;
        if (std::count_if(bundle.containers.begin(), bundle.containers.end(), isRoot) != 1)
            return std::nullopt;
        std::iter_swap(bundle.containers.begin(),
                       std::find_if(bundle.containers.begin(), bundle.containers.end(), isRoot));

        if (const auto *widgets = root["widgets"].as_table())
            bundle.widgets = *widgets;
        for (const auto &name : widgetsIn(bundle))
            if (!bundle.widgets.get_as<toml::table>(name))
                return std::nullopt;
        if (!hasSaneSizes(bundle))
            return std::nullopt;
        return bundle;
    }

    std::string format(const Bundle &bundle)
    {
        const toml::table root = write(bundle);
        std::ostringstream text;
        text << toml::toml_formatter{root, toml::toml_formatter::default_flags &
                                               ~toml::format_flags::allow_unicode_strings}
             << '\n';
        return text.str();
    }

    std::optional<Bundle> parse(const std::string &text)
    {
        if (text.size() > kMaxFileBytes || !isPlainText(text))
            return std::nullopt;
        try
        {
            return read(toml::parse(text));
        }
        catch (const std::exception &)
        {
            return std::nullopt;
        }
    }

    std::string fileNameFor(const std::string &containerName)
    {
        std::string name = ContainerData::cleanName(containerName);
        std::replace_if(name.begin(), name.end(), [](char c) { return !isAllowedInFileName(c); }, '_');

        name.erase(0, name.find_first_not_of(' '));
        name.erase(name.find_last_not_of(' ') + 1);
        if (name.empty())
            return "Container";
        return isReserved(name) ? "_" + name : name;
    }

    bool exists(const std::filesystem::path &folder, const std::string &name)
    {
        try
        {
            return std::filesystem::exists(pathOf(folder, name));
        }
        catch (const std::exception &)
        {
            return false;
        }
    }

    bool save(const std::filesystem::path &folder, const std::string &name, const Bundle &bundle)
    {
        try
        {
            const std::string contents = format(bundle);
            if (!parse(contents))
                return false;
            return !SafeFile::write(pathOf(folder, name), contents);
        }
        catch (const std::exception &)
        {
            return false;
        }
    }

    std::vector<File> list(const std::filesystem::path &folder)
    {
        std::vector<File> files;
        try
        {
            if (!std::filesystem::is_directory(folder))
                return files;
            for (const auto &entry : std::filesystem::directory_iterator(folder))
            {
                const std::u8string extension = entry.path().extension().u8string();
                if (!entry.is_regular_file() || upper({extension.begin(), extension.end()}) != ".TOML")
                    continue;
                const std::u8string name = entry.path().stem().u8string();
                files.push_back({std::string(name.begin(), name.end()), readFile(entry.path())});
            }
        }
        catch (const std::exception &)
        {
        }
        std::sort(files.begin(), files.end(),
                  [](const File &a, const File &b) { return upper(a.name) < upper(b.name); });
        return files;
    }
}
