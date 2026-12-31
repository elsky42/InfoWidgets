#include "SummonSlots.h"

#include <algorithm>
#include <cmath>

namespace InfoWidgets
{
    namespace
    {
        int generalSlots(const SummonSlots::Pool &pool) { return std::max(0, static_cast<int>(std::ceil(pool.general))); }
        int reservedSlots(const SummonSlots::Pool &pool) { return std::max(0, static_cast<int>(std::floor(pool.reserved))); }
    }

    float SummonSlots::generalLimit(float perkLimit, float cappedBonus)
    {
        const float limit = perkLimit + cappedBonus;
        return perkLimit >= 1.0f ? std::max(1.0f, limit) : limit;
    }

    int SummonSlots::limit(SummonType type) const
    {
        const auto &pool = pools[static_cast<std::size_t>(type)];
        return generalSlots(pool) + reservedSlots(pool);
    }

    int SummonSlots::totalActive() const
    {
        int total = untyped;
        for (const auto &pool : pools)
            total += pool.active;
        return total;
    }

    int SummonSlots::totalLimit() const
    {
        int general = 0;
        int reserved = 0;
        for (const auto &pool : pools)
        {
            general = std::max(general, generalSlots(pool));
            reserved += reservedSlots(pool);
        }
        return general + reserved;
    }

    bool SummonSlots::onlyOneTypeActive() const
    {
        const auto types = std::count_if(pools.begin(), pools.end(), [](const Pool &pool) { return pool.active > 0; });
        return types == 1 && untyped == 0;
    }
}
