/**
 * @file UnitEffects.cpp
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

#include "game/UnitEffects.hpp"

#include "game/cScreenShake.h"
#include "utils/common.h"

UnitEffects::UnitEffects(AudioContext *audioContext, cMapCamera *mapCamera, cGameObjectContext *objects, cScreenShake *screenShake)
    : m_audioContext(audioContext)
    , m_mapCamera(mapCamera)
    , m_objects(objects)
    , m_screenShake(screenShake)
{
}

void UnitEffects::playSoundAtCell(audioID sound, int cell) const
{
    playSoundWithDistance(m_audioContext, m_mapCamera, m_objects, sound, distanceBetweenCellAndCenterOfScreen(cell, m_objects, m_mapCamera));
}

void UnitEffects::shakeScreen(int duration) const
{
    m_screenShake->shake(duration);
}
