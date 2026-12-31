#include <string>

#include "SummonSlots.h"
#include "TestSupport.h"

using namespace InfoWidgets;
using namespace InfoWidgets::TestSupport;

namespace
{
    using enum SummonType;

    SummonSlots slots(float general, int undead, int daedra, float undeadReserved = 0.0f, float daedraReserved = 0.0f)
    {
        SummonSlots result;
        for (auto &pool : result.pools)
            pool.general = general;
        result.pools[0].active = undead;
        result.pools[0].reserved = undeadReserved;
        result.pools[1].active = daedra;
        result.pools[1].reserved = daedraReserved;
        return result;
    }

    void expect(const SummonSlots &s, int total, int totalLimit, int undeadLimit, int daedraLimit, const std::string &what)
    {
        check(s.totalActive() == total, what + ": total active");
        check(s.totalLimit() == totalLimit, what + ": total limit");
        check(s.limit(Undead) == undeadLimit, what + ": undead limit");
        check(s.limit(Daedra) == daedraLimit, what + ": daedra limit");
    }

    void testGeneralAndReserved()
    {
        std::printf("two general slots and two reserved for undead, whatever is summoned\n");
        expect(slots(2, 0, 0, 2), 0, 4, 4, 2, "nothing");
        expect(slots(2, 2, 0, 2), 2, 4, 4, 2, "2 undead");
        expect(slots(2, 2, 1, 2), 3, 4, 4, 2, "2 undead, 1 daedra");
        expect(slots(2, 3, 1, 2), 4, 4, 4, 2, "3 undead, 1 daedra");
        expect(slots(2, 0, 2, 2), 2, 4, 4, 2, "2 daedra");
    }

    void testOtherSetups()
    {
        std::printf("other setups\n");
        expect(slots(1, 0, 0), 0, 1, 1, 1, "vanilla start");
        expect(slots(1, 1, 0), 1, 1, 1, 1, "vanilla full");
        expect(slots(1, 1, 1, 1, 1), 2, 3, 2, 2, "one slot reserved for each");
        expect(slots(1, 3, 0), 3, 1, 1, 1, "over the limit after losing a bonus");

        auto untyped = slots(2, 0, 0, 1);
        untyped.untyped = 1;
        expect(untyped, 1, 3, 3, 2, "a summon without a type only counts in the total");

        auto lord = slots(1, 3, 0);
        lord.pools[0].general = 5;
        expect(lord, 3, 5, 5, 1, "a bonus for undead only");

        expect(slots(2, 0, 0, -1), 0, 2, 2, 2, "negative reserved slots count as none");
    }

    void testGeneralLimit()
    {
        std::printf("a capped penalty never removes the last slot\n");
        checkNear(SummonSlots::generalLimit(1, -1), 1, "one slot stays");
        checkNear(SummonSlots::generalLimit(3, -1), 2, "one of three is lost");
        checkNear(SummonSlots::generalLimit(1, 2), 3, "a bonus is added");
        checkNear(SummonSlots::generalLimit(0, 0), 0, "already without slots");
    }

    void testOnlyOneType()
    {
        std::printf("the total knows when every summon has the same type\n");
        check(!slots(2, 0, 0).onlyOneTypeActive(), "nothing active");
        check(slots(2, 1, 0).onlyOneTypeActive(), "one undead");
        check(slots(2, 2, 0).onlyOneTypeActive(), "two undead");
        check(!slots(2, 1, 1).onlyOneTypeActive(), "a mix");

        auto untyped = slots(2, 0, 0);
        untyped.untyped = 1;
        check(!untyped.onlyOneTypeActive(), "only a summon without a type, which no other widget shows");
        untyped.pools[0].active = 1;
        check(!untyped.onlyOneTypeActive(), "undead and a summon without a type");
    }
}

int main()
{
    testGeneralAndReserved();
    testOtherSetups();
    testGeneralLimit();
    testOnlyOneType();

    return report();
}
