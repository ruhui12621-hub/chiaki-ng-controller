// SPDX-License-Identifier: LicenseRef-AGPL-3.0-only-OpenSSL
#pragma once

// Resolve a complete SDL enumeration before changing the active device.
// A newly attached pad never steals focus from an equal-priority pad.
struct ControllerChoice
{
    enum Kind { Other, Xbox, DualSense };
    int id = -1;
    Kind selected = Other;

    static Kind classify(unsigned vendor, unsigned product, bool xboxType)
    {
        if (vendor == 0x054c && (product == 0x0ce6 || product == 0x0df2))
            return DualSense;
        return vendor == 0x045e && xboxType ? Xbox : Other;
    }

    void consider(int candidate, Kind kind, bool current, bool xboxOnly)
    {
        if (candidate < 0 || kind == Other || (xboxOnly && kind != Xbox))
            return;
        if (kind > selected || (kind == selected && current)) {
            selected = kind;
            id = candidate;
        }
    }
};
