/**
 * @file AudioContext.hpp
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

#include "definitions.h"
#include "gameobjects/players/HouseID.hpp"
#include "utils/SoundPool.hpp"
#include "context/MusicChoice.hpp"
#include "utils/AudioID.hpp"

#include <memory>
#include <string_view>

class cSoundPlayer;
class cGameSettings;
class MusicJukeBox;

class AudioContext {
public:
    AudioContext(std::unique_ptr<cSoundPlayer> soundPlayer, cGameSettings* settings);
    ~AudioContext();

    // Low-level escape hatch for UI that adjusts raw player state directly
    // (volume sliders, instant mute) rather than going through game-level music logic.
    [[nodiscard]] cSoundPlayer* getSoundPlayer() const;

    void playSound(audioID sampleId) const; // Maximum volume
    void playSound(audioID sampleId, int vol) const;
    // `voice` lists the voice line per house (Atreides, Harkonnen, Ordos); other houses use the Atreides one
    void playVoice(const SoundPool &voice, houseID house) const;
    // Index of the named entry in the audio pack, or audioID::invalid (and an error in the log) when it is not in the pack.
    // Owners of a sound look it up once and keep the index.
    [[nodiscard]] audioID indexOf(std::string_view name) const;
    [[nodiscard]] int getMaxVolume() const;

    void playMusicByTypeForStateTransition(eMusicType iType, houseID humanHouse);
    bool playMusicByType(eMusicType iType, bool triggerWithVoice, bool isCurrentlyPlayingMission, houseID humanHouse);

    void thinkFast();

    void toggleMusic();
    void setMusicEnabled(bool enabled);
    void changeMusicVolume(int delta) const;

private:
    void startMusic(const MusicChoice &choice) const;

    std::unique_ptr<cSoundPlayer> m_soundPlayer;
    cGameSettings* m_settings = nullptr;

    std::unique_ptr<MusicJukeBox> m_jukeBox;
    audioID m_menuMusic = audioID::invalid;
    audioID m_scenarioMusic = audioID::invalid;
    audioID m_mentatMusicAtreides = audioID::invalid;
    audioID m_mentatMusicHarkonnen = audioID::invalid;
    audioID m_mentatMusicOrdos = audioID::invalid;
    MusicChoice m_newMusic;
    int m_newMusicCountdown;
};
