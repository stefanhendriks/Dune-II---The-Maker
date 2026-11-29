/**
 * @file UnitEffects.hpp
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

#include "utils/AudioID.hpp"

class AudioContext;
class cGameObjectContext;
class cMapCamera;
class cScreenShake;

/**
 * What a unit makes you hear and feel: a sound played at a cell (louder the closer it is to the screen) and a
 * screen shake. Keeps audio, camera and screen shake out of cUnit's logic.
 */
class UnitEffects {
public:
    UnitEffects(AudioContext *audioContext, cMapCamera *mapCamera, cGameObjectContext *objects, cScreenShake *screenShake);

    void playSoundAtCell(audioID sound, int cell) const;
    void shakeScreen(int duration) const;

private:
    AudioContext *m_audioContext;
    cMapCamera *m_mapCamera;
    cGameObjectContext *m_objects;
    cScreenShake *m_screenShake;
};
