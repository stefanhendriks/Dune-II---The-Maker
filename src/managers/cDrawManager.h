/**
 * @file cDrawManager.h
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
class cKeyboardEvent;
class cPoint;
class cBuildingListDrawer;
class cMapDrawer;
class cMessageDrawer;
class cMiniMapDrawer;
class cMouseDrawer;
class cOrderDrawer;
class cParticleDrawer;
class cPlaceItDrawer;
class CreditsDrawer;
//#include "drawers/cSideBarDrawer.h"
#include "drawers/cStructureDrawer.h"

#include "observers/cInputObserver.h"
struct s_MouseEvent;

#include <memory>

class cPlayer;
struct SDL_Surface;
class Texture;
class GameContext;
class Graphics;
class SDLDrawer;
class cSideBarDrawer;
class GameContext;
class GameStateTransition;
class cGameObjectContext;
class cMapCamera;
class cMouse;
class cRectangle;
class cGameSettings;
class cStructureUtils;
struct sGameServices;

/**
 * Candidate class for PlayingMissionState (draw function?), but also for SelectYourNextConquestState (drawing
 * message bar is re-used there)
 */
class cDrawManager : cInputObserver {

public:
    explicit cDrawManager(GameContext *ctx, cPlayer *thePlayer, sGameServices *services);
    ~cDrawManager();

    void drawCombatState();

    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;

    cMiniMapDrawer *getMiniMapDrawer() {
        return m_miniMapDrawer.get();
    }

    cOrderDrawer *getOrderDrawer() {
        return m_orderDrawer.get();
    }

    cMouseDrawer *getMouseDrawer() {
        return m_mouseDrawer.get();
    }

    cPlaceItDrawer *getPlaceItDrawer() {
        return m_placeitDrawer.get();
    }

    cBuildingListDrawer *getBuildingListDrawer();

    bool isOverPanelIcon(const cPoint &point) const;

    void drawMouse();

    void drawCombatMouse();

    void setPlayerToDraw(cPlayer *playerToDraw);

    void think();

    void init();

    void missionInit();

    void thinkFast_statePlaying();

    void thinkFast();

    void drawMessageBar();

    void setMessage(std::string msg, bool keepMessage = false);

    void setKeepMessage(bool value);

    void regionInit(int offsetX, int offsetY);

    bool hasMessage();

    void reset();
protected:
    void drawSidebar();

    void drawCredits();

    void drawStructurePlacing();

    void drawMessage();

    void drawRallyPoint();

    void drawTopBarBackground();

private:
    void drawOptionBar();

    void drawDebugInfoUsages() const;

    // void drawNotifications();

    // Properties:
    std::unique_ptr<cSideBarDrawer> m_sidebarDrawer;
    std::unique_ptr<CreditsDrawer> m_creditsDrawer;
    std::unique_ptr<cOrderDrawer> m_orderDrawer;
    std::unique_ptr<cMapDrawer> m_mapDrawer;
    std::unique_ptr<cMiniMapDrawer> m_miniMapDrawer;
    std::unique_ptr<cParticleDrawer> m_particleDrawer;
    std::unique_ptr<cMessageDrawer> m_messageDrawer;
    std::unique_ptr<cPlaceItDrawer> m_placeitDrawer;
    std::unique_ptr<cStructureDrawer> m_structureDrawer;
    Color m_sidebarColor;
    std::unique_ptr<Texture> m_btnOptions;
    bool m_drawToolTip = false;
    // TODO: bullet/projectile drawer
    cPlayer *m_player = nullptr;
    GameContext *m_ctx = nullptr;
    cTextDrawer *m_textDrawer = nullptr;
    SDLDrawer* m_sdlDrawer = nullptr;
    Graphics* m_gfxinter = nullptr;
    Graphics* m_gfxdata = nullptr;
    std::unique_ptr<cMouseDrawer> m_mouseDrawer;
    GameStateTransition* m_stateTransitions = nullptr;
    cMouse* m_mouse = nullptr;
    cRectangle* m_mapViewport = nullptr;
    cGameObjectContext* m_objects = nullptr;
    cMapCamera* m_mapCamera = nullptr;
    cGameSettings* m_gameSettings = nullptr;
    cStructureUtils* m_structureUtils = nullptr;
    sGameServices* m_services = nullptr;

    void onKeyDown(const cKeyboardEvent &event);

    void onKeyPressed(const cKeyboardEvent &event);
private:
    // graphics resolved once from the pack
    SurfaceID m_surfBtnOptions = SurfaceID::invalid;
    SurfaceID m_surfMouseMove = SurfaceID::invalid;
    TextureID m_texMouseMove = TextureID::invalid;
    TextureID m_texBmpTopbarBackground = TextureID::invalid;
    TextureID m_texBmpGeraldTopBar = TextureID::invalid;
};
