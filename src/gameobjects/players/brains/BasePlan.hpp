/**
 * @file BasePlan.hpp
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

#include "gameobjects/structures/StructureID.hpp"

#include <algorithm>
#include <optional>
#include <vector>

namespace brains {

// Where the structures of a player stand, and which ones were destroyed: those get rebuilt on the same cell.
class BasePlan {
public:
    // a structure of the player was placed. On the cell of a destroyed one of the same type, it is the rebuilt one.
    void structureCreated(int cell, structureID type, int structureId)
    {
        const auto lost = std::ranges::find_if(m_structures, [&](const Entry &entry) {
            return entry.isDestroyed && entry.cell == cell && entry.type == type;
        });
        if (lost != m_structures.end()) {
            lost->structureId = structureId;
            lost->isDestroyed = false;
        } else {
            m_structures.push_back({cell, type, structureId, false, 0});
        }
    }

    void structureDestroyed(int structureId)
    {
        for (Entry &entry : m_structures) {
            if (entry.structureId == structureId) {
                entry.isDestroyed = true;
                entry.destroyedAt = ++m_destructions;
            }
        }
    }

    // destroyed structures of this type, not rebuilt yet
    int lostCount(structureID type) const
    {
        return static_cast<int>(std::ranges::count_if(m_structures, [&](const Entry &entry) {
            return entry.isDestroyed && entry.type == type;
        }));
    }

    // any structure is destroyed and not rebuilt yet
    bool hasLost() const
    {
        return std::ranges::any_of(m_structures, [](const Entry &entry) { return entry.isDestroyed; });
    }

    // the cell of the structure of this type that was destroyed first
    std::optional<int> cellToRebuild(structureID type) const
    {
        const Entry *first = nullptr;
        for (const Entry &entry : m_structures) {
            if (entry.isDestroyed && entry.type == type && (!first || entry.destroyedAt < first->destroyedAt)) {
                first = &entry;
            }
        }
        if (!first) return std::nullopt;
        return first->cell;
    }

    // the structure of this type that was destroyed first is rebuilt on another cell, because its own cell is no good
    void relocateRebuild(structureID type, int newCell)
    {
        Entry *first = nullptr;
        for (Entry &entry : m_structures) {
            if (entry.isDestroyed && entry.type == type && (!first || entry.destroyedAt < first->destroyedAt)) {
                first = &entry;
            }
        }
        if (first) {
            first->cell = newCell;
        }
    }

    // the structure of this type that was destroyed first is not rebuilt, because there is no room for it
    void abandonRebuild(structureID type)
    {
        auto first = m_structures.end();
        for (auto it = m_structures.begin(); it != m_structures.end(); ++it) {
            if (it->isDestroyed && it->type == type && (first == m_structures.end() || it->destroyedAt < first->destroyedAt)) {
                first = it;
            }
        }
        if (first != m_structures.end()) {
            m_structures.erase(first);
        }
    }

private:
    struct Entry {
        int cell;
        structureID type;
        int structureId;
        bool isDestroyed;
        int destroyedAt; // counts the destructions, so the first one destroyed is the first to be rebuilt
    };

    std::vector<Entry> m_structures;
    int m_destructions = 0;
};

}
