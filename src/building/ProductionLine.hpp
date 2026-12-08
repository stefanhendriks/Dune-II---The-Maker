/**
 * @file ProductionLine.hpp
 *
 * Dune 2 - The Maker
 *
 * @author Stefan Hendriks & the D2TM Team
 * @www http://www.dune2themaker.com
 * @copyright Copyright (c) 2002 - 2026 Stefan Hendriks and contributors
 * @license This software is released under the MIT License. See LICENSE.md.
 *
 * Note: Dune 2 is a trademark of Westwood Studios/Electronic Arts.
 *
 * This is a non-commercial educational project.
 */

#pragma once

// A production line is a list plus sublist: factories share a list (sidebar tab), but each has its own sublist.
// Returns true when another item on the line of the given item is being built.
template <typename Items, typename Item>
bool isProductionLineBusy(const Items &items, Item *item)
{
    for (Item *other : items) {
        if (other == nullptr || other == item) continue;
        if (other->getList() == item->getList() && other->getSubList() == item->getSubList() && other->isBuilding()) return true;
    }
    return false;
}
