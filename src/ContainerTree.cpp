#include "ContainerTree.h"

#include <algorithm>
#include <charconv>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <utility>

namespace InfoWidgets::ContainerTree
{
    namespace
    {
        std::vector<const Container *> chainFrom(const Forest &containers, const Container *start)
        {
            std::vector<const Container *> chain;
            for (const auto *current = start; current && std::find(chain.begin(), chain.end(), current) == chain.end();
                 current = parentOf(containers, current->id, true))
                chain.push_back(current);
            return chain;
        }
    }

    const Container *find(const Forest &containers, const std::string &id)
    {
        for (const auto &container : containers)
            if (container.id == id)
                return &container;
        return nullptr;
    }

    Container *find(Forest &containers, const std::string &id)
    {
        return const_cast<Container *>(find(std::as_const(containers), id));
    }

    const Container *parentOf(const Forest &containers, const std::string &childId, bool childIsContainer)
    {
        const ContainerChild wanted{childIsContainer, childId};
        for (const auto &container : containers)
            if (std::find(container.children.begin(), container.children.end(), wanted) != container.children.end())
                return &container;
        return nullptr;
    }

    bool isTopLevel(const Forest &containers, const Container &container)
    {
        return parentOf(containers, container.id, true) == nullptr;
    }

    const Container *topLevelAncestorOf(const Forest &containers, const std::string &widgetName)
    {
        const auto chain = chainFrom(containers, parentOf(containers, widgetName, false));
        return chain.empty() ? nullptr : chain.back();
    }

    float scaleOf(const Forest &containers, const Container &container)
    {
        float scale = 1.0f;
        for (const auto *ancestor : chainFrom(containers, &container))
            scale *= ancestor->sizeScale;
        return scale;
    }

    const Container *tableOf(const Forest &containers, const Container &container)
    {
        const auto *parent = parentOf(containers, container.id, true);
        return container.layout == LayoutMode::Row && parent && parent->layout == LayoutMode::Table ? parent : nullptr;
    }

    void copyGapInside(Forest &containers, const std::string &id)
    {
        const auto *source = find(containers, id);
        if (!source)
            return;
        const float drawnGap = source->gap * scaleOf(containers, *source);
        for (const auto &child : source->children)
        {
            if (!child.isContainer)
                continue;
            if (auto *nested = find(containers, child.id))
            {
                const float scale = scaleOf(containers, *nested);
                nested->gap = scale > 0.0f ? drawnGap / scale : source->gap;
                nested->columnGap = nested->gap;
                copyGapInside(containers, child.id);
            }
        }
    }

    bool wouldCycle(const Forest &containers, const std::string &containerId, const std::string &candidateChildId)
    {
        const auto chain = chainFrom(containers, find(containers, containerId));
        return containerId == candidateChildId ||
               std::any_of(chain.begin(), chain.end(),
                           [&](const Container *link) { return link->id == candidateChildId; });
    }

    void detachChild(Forest &containers, const std::string &childId, bool childIsContainer)
    {
        const ContainerChild detached{childIsContainer, childId};
        for (auto &container : containers)
            std::erase(container.children, detached);
    }

    bool moveInto(Forest &containers, const ContainerChild &child, const std::string &targetId)
    {
        const ContainerChild moved = child;
        if (!find(containers, targetId) || (moved.isContainer && wouldCycle(containers, targetId, moved.id)))
            return false;

        const auto *parent = parentOf(containers, moved.id, moved.isContainer);
        if (parent && parent->id == targetId)
            return false;

        detachChild(containers, moved.id, moved.isContainer);
        find(containers, targetId)->children.push_back(moved);
        return true;
    }

    std::optional<float> moveKeepingSize(Forest &containers, const ContainerChild &child, const std::string &targetId)
    {
        const ContainerChild moved = child;
        const auto *parent = parentOf(containers, moved.id, moved.isContainer);
        const float before = parent ? scaleOf(containers, *parent) : 1.0f;
        if (!moveInto(containers, moved, targetId))
            return std::nullopt;

        const float after = scaleOf(containers, *find(containers, targetId));
        const float ratio = before > 0.0f && after > 0.0f ? before / after : 1.0f;
        if (moved.isContainer)
            if (auto *container = find(containers, moved.id))
                container->sizeScale *= ratio;
        return ratio;
    }

    namespace
    {
        std::ptrdiff_t indexOf(const Container &parent, const ContainerChild &child)
        {
            return std::find(parent.children.begin(), parent.children.end(), child) - parent.children.begin();
        }
    }

    bool canShift(const Forest &containers, const ContainerChild &child, int by)
    {
        const auto *parent = parentOf(containers, child.id, child.isContainer);
        if (!parent)
            return false;
        const std::ptrdiff_t target = indexOf(*parent, child) + by;
        return target >= 0 && target < std::ssize(parent->children);
    }

    bool shiftChild(Forest &containers, const ContainerChild &child, int by)
    {
        if (!canShift(containers, child, by))
            return false;
        auto &parent = *find(containers, parentOf(containers, child.id, child.isContainer)->id);
        const auto from = parent.children.begin() + indexOf(parent, child);
        std::iter_swap(from, from + by);
        return true;
    }

    namespace
    {
        constexpr float kTextSize = 0.02f;
        constexpr float kIconToText = 0.7f;
        constexpr float kSmallest = 0.005f;
        constexpr float kLargest = 0.05f;

        std::optional<float> drawnSizeInside(const Forest &containers, const Container &container, bool icon,
                                             const WidgetSizeLookup &sizeOf)
        {
            for (const auto &child : container.children)
            {
                std::optional<float> drawn;
                if (!child.isContainer)
                {
                    if (const auto found = sizeOf(child.id); found && found->isIcon == icon)
                        drawn = found->size * scaleOf(containers, container);
                }
                else if (const auto *nested = find(containers, child.id))
                {
                    drawn = drawnSizeInside(containers, *nested, icon, sizeOf);
                }
                if (drawn && *drawn > 0.0f)
                    return drawn;
            }
            return std::nullopt;
        }

        std::optional<float> neighbourSize(const Forest &containers, const Container *target, bool icon,
                                           const WidgetSizeLookup &sizeOf)
        {
            for (const auto *ancestor : chainFrom(containers, target))
                if (const auto drawn = drawnSizeInside(containers, *ancestor, icon, sizeOf))
                    return drawn;
            return std::nullopt;
        }
    }

    float sizeWhenAdded(const Forest &containers, const std::string &targetId, const WidgetSize &added,
                        const WidgetSizeLookup &sizeOf)
    {
        const auto *target = find(containers, targetId);
        float scale = target ? scaleOf(containers, *target) : 1.0f;
        if (scale <= 0.0f)
            scale = 1.0f;

        if (const auto same = neighbourSize(containers, target, added.isIcon, sizeOf))
            return *same / scale;

        const float ratio = added.isIcon ? kIconToText : 1.0f / kIconToText;
        if (const auto other = neighbourSize(containers, target, !added.isIcon, sizeOf))
            return *other * ratio / scale;

        const float own = added.size * scale;
        if (own >= kSmallest && own <= kLargest)
            return added.size;
        return kTextSize * (added.isIcon ? kIconToText : 1.0f) / scale;
    }

    int siblingsShiftedByUngroup(const Forest &containers, const std::string &id)
    {
        const auto *parent = parentOf(containers, id, true);
        if (!parent || parent->layout == LayoutMode::None)
            return 0;
        return static_cast<int>(parent->children.size()) - 1;
    }

    Inherited inheritedFor(const Forest &containers, const std::string &widgetName)
    {
        Inherited inherited;
        const Container *parent = parentOf(containers, widgetName, false);
        if (!parent)
            return inherited;

        if (parent->layout != LayoutMode::None)
            inherited.positionedBy = parent;
        inherited.scale = scaleOf(containers, *parent);
        inherited.table = parent->layout == LayoutMode::Table ? parent : tableOf(containers, *parent);
        for (const auto *ancestor : chainFrom(containers, parent))
            if (ancestor->overrideColor && !inherited.color)
                inherited.color = ancestor;
        return inherited;
    }

    bool sanitize(Forest &containers)
    {
        std::unordered_set<std::string> ids;
        std::size_t dropped = std::erase_if(containers, [&](const Container &container) {
            return container.id.empty() || !ids.insert(container.id).second;
        });

        std::unordered_map<std::string, std::string> parents;
        const auto wouldClose = [&](const std::string &candidate, std::string node) {
            while (node != candidate)
            {
                const auto above = parents.find(node);
                if (above == parents.end())
                    return false;
                node = above->second;
            }
            return true;
        };

        std::unordered_set<std::string> claimedWidgets;
        for (auto &container : containers)
            dropped += std::erase_if(container.children, [&](const ContainerChild &child) {
                if (!child.isContainer)
                    return child.id.empty() || !claimedWidgets.insert(child.id).second;
                if (!ids.contains(child.id) || parents.contains(child.id) || wouldClose(child.id, container.id))
                    return true;
                parents[child.id] = container.id;
                return false;
            });

        return dropped > 0;
    }

    int nextIdAfter(const Forest &containers)
    {
        int next = 1;
        for (const auto &container : containers)
        {
            const std::string &id = container.id;
            const char *end = id.data() + id.size();
            int number = 0;
            if (!id.starts_with('c'))
                continue;
            if (const auto parsed = std::from_chars(id.data() + 1, end, number); parsed.ec == std::errc{} && parsed.ptr == end)
                next = std::max(next, number + 1);
        }
        return next;
    }
}
