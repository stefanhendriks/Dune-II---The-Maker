/**
 * @file cSetupSkirmishState.h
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
#include "cGameState.h"
struct sGameServices;
#include "controls/cKeyboardEvent.h"
#include "definitions.h"
#include "controls/sMouseEvent.h"
#include "utils/cRectangle.h"
#include "utils/Color.hpp"
#include <memory>
#include <functional>
#include <vector>
#include "gameobjects/units/UnitTypeID.hpp"

struct SDL_Surface;

class cMouse;
class cPreviewMaps;
class cRandomMapGenerator;
class Graphics;
class SDLDrawer;
class cTextDrawer;
class cGameSettings;
class ScenarioFlow;
class cEventEmitter;
class AudioContext;
class GameStateTransition;
class cScreenFader;
class cMapCamera;
class cGameConditionChecker;
class GuiButton;
class GuiWindow;

struct s_DataCampaign;
class cGameObjectContext;

struct s_SkirmishPlayer {
    bool bHuman;
    bool bPlaying;
    int startingUnits;
    int iCredits;
    houseID iHouse;
    int team;
};

class cSetupSkirmishState : public cGameState {

public:
    // starts the skirmish as it is set up now once more, for the auto-test
    void startAgain() {
        prepareSkirmishGameToPlayAndTransitionToCombatState(iSkirmishMap);
    }

    explicit cSetupSkirmishState(sGameServices* services, cPreviewMaps* previewMaps, s_DataCampaign* dataCompaign);
    ~cSetupSkirmishState() override;

    void thinkFast() override;
    void draw() const override;

    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;

    eGameStateType getType() override;

private:
    cTextDrawer* m_textDrawer = nullptr;
    cGameSettings* m_settings = nullptr;
    ScenarioFlow* m_scenarioFlow = nullptr;
    cEventEmitter* m_eventEmitter = nullptr;
    AudioContext* m_audioContext = nullptr;
    GameStateTransition* m_stateTransitions = nullptr;
    cMapCamera* m_mapCamera = nullptr;
    cGameConditionChecker* m_gameConditionChecker = nullptr;
    cScreenFader* m_screenFader = nullptr;
    cGameObjectContext* m_objects = nullptr;
    sGameServices* m_services = nullptr;
    s_DataCampaign* m_dataCampaign = nullptr;
    cPreviewMaps* m_previewMaps = nullptr;
    Graphics* m_gfxinter = nullptr;
    cMouse *m_mouse = nullptr;

    s_SkirmishPlayer skirmishPlayer[MAX_PLAYERS] = {};
    
    std::unique_ptr<cRandomMapGenerator> randomMapGenerator;

    bool guiDrawFrame(int x, int y, int width, int height) const ;
    bool guiDrawFramePressed(int x1, int y1, int width, int height) const;

    std::function<void()> nextFunction;
    std::function<void()> previousFunction;

    int mapStartingIndexToDisplay;          // index of which maps are currently being displayed in the map list
    int maxMapsInSelectArea = 0;            // maximum number of maps that can be displayed in the select area
    int maxMapsInSelectAreaHorizontally;    // maximum number of maps that can be displayed in the select area, horizontally
    int maxMapsInSelectAreaVertically;      // maximum number of maps that can be displayed in the select area, vertically
    int iSkirmishMap;			            // what map is selected

    int spawnWorms;
    bool m_spectator = false;
    bool spawnBlooms;
    bool detonateBlooms;
    int iStartingPoints;
    int techLevel;

    // Colors
    Color colorLightBackground;
    Color colorDarkishBorder;
    Color colorDarkerYellow;
    Color colorDisabled;
    Color colorOtherBorder;

    // Some basic layout coordinates
    int topBarHeight;
    int previewMapHeight;
    int previewMapWidth;
    int widthOfRightColumn;
    int mapItemButtonHeight;
    int mapItemButtonWidth;

    // screen
    int screen_x, screen_y;

    // Rects
    cRectangle topBar;
    cRectangle playerTitleBar;
    cRectangle topRightBox;
    cRectangle playerList;
    cRectangle mapList;
    cRectangle mapListTitle;

    cRectangle previewMapTitle; // the title above the sidebar of the preview map
    cRectangle previewMap; // the sidebar where the map is within
    cRectangle previewMapRect; // the actual 'map' image

    cRectangle startPointsRect;
    cRectangle wormsRect;
    cRectangle bloomsRect;
    cRectangle detonateBloomsRect;
    cRectangle techLevelRect;
    cRectangle selectArea;

    std::unique_ptr<GuiButton> backButton;
    std::unique_ptr<GuiButton> startButton;
    std::unique_ptr<GuiButton> modifyButton;
    std::unique_ptr<GuiButton> newMapButton;
    std::unique_ptr<GuiButton> surpriseMeButton;
    std::unique_ptr<GuiButton> nextMapButton;
    std::unique_ptr<GuiButton> previousMapButton;

    std::vector<std::unique_ptr<GuiWindow>> m_panels; // frames of the screen, drawn in this order
    std::unique_ptr<GuiWindow> m_bottomBar;           // drawn after the player list

    // Functions
    void prepareSkirmishGameToPlayAndTransitionToCombatState(int iSkirmishMap);

    // Returns the starting-unit types that are allowed at the given tech level.
    std::vector<unitTypeID> getEligibleStartingUnitTypes(int forTechLevel) const;

    void surpriseMe();

    void onMouseLeftButtonClicked(const s_MouseEvent &event);
    void onMouseRightButtonClicked(const s_MouseEvent &event);    

    void drawMapList(const cRectangle &mapList) const;

    void drawWorms(const cRectangle &wormsRect) const;

    void drawBlooms(const cRectangle &bloomsRect) const;

    void drawDetonateBlooms(const cRectangle &detonateBloomsRect) const;

    void drawPreviewMapAndMore(const cRectangle &previewMapRect) const;

    void drawStartPoints(int iStartingPoints, const cRectangle &startPoints) const;

    void drawPlayerBrain(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &brainRect) const;

    void drawHouse(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &houseRec) const;

    void drawCredits(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &creditsRect) const;

    Color getTextColorForRect(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &rect) const;

    void drawStartingUnits(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &startingUnitsRect) const;

    void drawTeams(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &teamsRect) const;

    void drawTechLevel(const cRectangle &techRect) const;

    void onMouseMovedTo(const s_MouseEvent &event);

    void generateRandomMap();


    void onMouseLeftButtonClickedAtStartPoints();
    void onMouseRightButtonClickedAtStartPoints();

    void onMouseLeftButtonClickedAtWorms();
    void onMouseRightButtonClickedAtWorms();

    void onMouseLeftButtonClickedAtMapList(const cRectangle &selectMapRect);
    void onMouseLeftButtonClickedAtSpawnBlooms();
    void onMouseLeftButtonClickedAtDetonateBlooms();

    void onMouseLeftButtonClickedAtPlayerList();
    void onMouseRightButtonClickedAtPlayerList();

    void onMouseLeftButtonClickedAtTechLevel();
    void onMouseRightButtonClickedAtTechLevel();

    void moveCursor(int deltaX, int deltaY);
private:
    // graphics resolved once from the pack
    TextureID m_texBmpUnknownmap = TextureID::invalid;
};
