// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#include "controllerchoice.h"
#include "xboxdirect.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>

int main()
{
    using C = ControllerChoice;
    const auto xbox = C::classify(0x045e, 0x02ff, true);
    const auto ds = C::classify(0x054c, 0x0ce6, false);
    const auto edge = C::classify(0x054c, 0x0df2, false);
    assert(xbox == C::Xbox && ds == C::DualSense && edge == ds);
    assert(C::classify(0x045e, 123, false) == C::Other);
    assert(C::classify(0x054c, 0x05c4, false) == C::Other);
    int previous = -1;
    auto scan = [&](std::initializer_list<int> ids, int expected, bool forced=false) {
        C choice;
        for (int id : ids)
            choice.consider(id, id==2 ? ds : id==3 ? edge : xbox, id==previous, forced);
        assert(choice.id == expected);
        previous = choice.id;
    };
    scan({}, -1);
    scan({1}, 1);
    scan({4,1}, 1);
    scan({1,2}, 2);
    scan({3,2,1}, 2);
    scan({1,3}, 3);
    scan({1}, 1);
    scan({}, -1);
    scan({2,1}, 2);
    scan({2,1}, 1, true);
    scan({2}, -1, true);
    XboxDirect motors;
    uint8_t effect[10]={80,255,0};
    motors.rumble(255,255,100);
    motors.triggers(6,effect,6,effect,100);
    motors.clear();
    assert(motors.read(255,255,101)==XboxDirect::Power{});
    std::puts("Xbox, DualSense, Edge, swap, release and empty selection passed");
}
