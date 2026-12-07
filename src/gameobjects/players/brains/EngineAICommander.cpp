/**
 * @file EngineAICommander.cpp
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

#include "EngineAICommander.hpp"

#include "context/cGameObjectContext.h"
#include "gameobjects/units/cUnit.h"

#include <utility>

namespace brains {

EngineAICommander::EngineAICommander(cGameObjectContext *objects) : m_objects(objects)
{
}

void EngineAICommander::moveTo(UnitId unit, CellId cell)
{
    m_objects->getUnit(std::to_underlying(unit))->move_to(std::to_underlying(cell));
}

void EngineAICommander::die(UnitId unit)
{
    m_objects->getUnit(std::to_underlying(unit))->die(false, false);
}

}
