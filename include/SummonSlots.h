#pragma once

#include <array>
#include <cstddef>

namespace InfoWidgets
{
    enum class SummonType : std::size_t
    {
        Undead,
        Daedra,
        Spirit,
        Illusion
    };

    inline constexpr std::size_t kSummonTypeCount = 4;

    struct SummonSlots
    {
        struct Pool
        {
            int active{0};
            float general{1.0f};
            float reserved{0.0f};
        };

        std::array<Pool, kSummonTypeCount> pools{};
        int untyped{0};

        static float generalLimit(float perkLimit, float cappedBonus);

        int active(SummonType type) const { return pools[static_cast<std::size_t>(type)].active; }
        int limit(SummonType type) const;

        int totalActive() const;
        int totalLimit() const;
        bool onlyOneTypeActive() const;
    };
}
