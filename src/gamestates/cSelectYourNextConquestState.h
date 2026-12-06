/**
 * @file cSelectYourNextConquestState.h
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

#include "utils/GraphicsID.hpp"
#include "gameobjects/players/HouseID.hpp"
#include "definitions.h"
#include "cGameState.h"

#include <array>
#include <memory>
#include <optional>
#include <string>


class GuiButton;
struct SDL_Surface;
class cMouse;
class ScenarioLoader;

class Texture;
class Graphics;
class GameContext;
class SDLDrawer;
class ScenarioFlow;
class AudioContext;
class GameStateTransition;
class MentatFlow;
class MissionFlow;
class cGameSettings;
class cTextDrawer;
class cGameObjectContext;
class cDrawManager;

struct s_DataCampaign;
enum eRegionState {
    REGSTATE_INIT,                   // Initialization
    REGSTATE_INTRODUCTION,           // The very beginning, ie "3 houses have come to Dune" and ends with drawing the dune regions
    REGSTATE_CONQUER_REGIONS,        // here we change state of regions, ie some regions get conquered / change sides
    REGSTATE_SELECT_NEXT_CONQUEST,   // here the user may select the next area to attack
    REGSTATE_FADEOUT                 // the player clicked on a region and we fade out
};

// these are the 3 iconic 'scenes' the campaign overview shows, and ends with "Select your next conquest
enum eRegionSceneState {
    SCENE_INIT,                         // load data first
    SCENE_THREE_HOUSES_COME_FOR_DUNE,   // ...
    SCENE_TO_TAKE_CONTROL_OF_THE_LAND,  // ...
    SCENE_THAT_HAS_BECOME_DIVIDED,      // ...
    SCENE_SELECT_YOUR_NEXT_CONQUEST     // this transitions to the next regionState "CONQUER_REGIONS"
};

class cRegion {
public:
    houseID iHouse;         // who (which house) owns this?
    std::optional<houseID> oldHouse; // avoid recreate Texture (empty: not created yet)
    int x, y;           // x and y position of the region
    int iAlpha;         // Alpha (0 = not visible, > 0 goes up to 255)
    TextureID iTile;          // tile refering to gfxworld.dat
    bool bSelectable;   // selectable for attacking (default = false)
    SDL_Surface *bmp;        // the original bmp
    Texture *bmpColor; // the bmp (created! and thus must be destroyed) on same bitdepth as bmp_screen
};

class cSelectYourNextConquestState : public cGameState {

public:
    explicit cSelectYourNextConquestState(sGameServices* services, ScenarioLoader* scenarioLoader, s_DataCampaign* dataCompaign);
    ~cSelectYourNextConquestState() override;
    static constexpr int MAX_REGIONS = 27;

    
    void thinkFast() override;
    void draw() const override;

    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;

    eGameStateType getType() override;

    // !? need to figure out what this does exactly
    void setRegionConquer(int iRegionIndex, int iRegion) {
        iRegionConquer[iRegionIndex] = iRegion;
    }

    void setRegionHouse(int iRegionIndex, houseID iHouse) {
        iRegionHouse[iRegionIndex] = iHouse;
    }

    void setRegionText(int iRegionIndex, const std::string &txt) {
        cRegionText[iRegionIndex] = txt.substr(0, 254); // the old char buffer held at most 254 characters
    }

    void regionSetupLostMission();
    void regionSetupNextMission(int iMission, houseID iHouse);
    void installWorld();

    void conquerRegions();

    void calculateOffset();

    void fastForwardUntilMission(int missionNr, houseID house);

private:
    cGameSettings* m_settings = nullptr;
    ScenarioFlow* m_scenarioFlow = nullptr;
    AudioContext* m_audioContext = nullptr;
    GameStateTransition* m_stateTransitions = nullptr;
    MentatFlow* m_mentatFlow = nullptr;
    MissionFlow* m_missionFlow = nullptr;
    cTextDrawer* m_textDrawer = nullptr;
    cGameObjectContext* m_objects = nullptr;
    s_DataCampaign* m_dataCampaign = nullptr;
    Graphics* m_gfxworld = nullptr;
    Graphics* m_gfxinter = nullptr;
    cMouse* m_mouse = nullptr;
    cDrawManager *m_drawManager = nullptr;
    ScenarioLoader* m_scenarioLoader = nullptr;
    eRegionState state;

    eRegionSceneState regionSceneState;
    int iRegionSceneAlpha;          // scene alpha

    int iRegionConquer[MAX_REGIONS];     // INDEX = REGION NR , > -1 means conquered..
    houseID iRegionHouse[MAX_REGIONS];       // I guess... this is the house that the conquered region will become

    std::array<std::string, MAX_REGIONS> cRegionText; // text for this

    int offsetX;
    int offsetY;

    int selectNextConquestAlpha;

    int regionMouseIsHoveringOver;

    SDL_Surface *regionClickMapBmp;  // this is the bmp for determine player'choice.

    bool isFinishedConqueringRegions = true;

    bool fastForward = false;

    std::unique_ptr<GuiButton> m_guiBtnToMissionSelect;

    // Functions
    void regionDraw(cRegion &regionPiece) const;

    void drawStateSelectYourNextConquest() const;

    void drawStateConquerRegions() const;

    void drawStateIntroduction() const;

    void drawLogoInFourCorners(houseID iHouse) const;

    void transitionToNextRegionSceneState(eRegionSceneState newSceneState);

    void drawRegion(cRegion &regionPiece) const;

    void onMouseMove(const s_MouseEvent &event);

    int regionOver(int mouseX, int mouseY);
    void regionNew(int x, int y, int iAlpha, houseID iHouse, TextureID iTile);

    cRegion *getRegionMouseIsOver() const;

    void loadScenarioAndTransitionToNextState(int iMission);

    bool onMouseLeftButtonClicked(const s_MouseEvent &event);
    mutable std::array<cRegion, MAX_REGIONS> world;
private:
    // graphics resolved once from the pack
    SurfaceID m_surfWorldDuneClick = SurfaceID::invalid;
    TextureID m_texBmpNextconq = TextureID::invalid;
    TextureID m_texBmpNcatr = TextureID::invalid;
    TextureID m_texBmpNcord = TextureID::invalid;
    TextureID m_texBmpNchar = TextureID::invalid;
    TextureID m_texBmpGameDune = TextureID::invalid;
    TextureID m_texWorldDune = TextureID::invalid;
    TextureID m_texWorldDuneRegions = TextureID::invalid;
};
