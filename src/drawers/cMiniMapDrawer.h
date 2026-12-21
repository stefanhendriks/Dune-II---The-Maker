/**
 * @file cMiniMapDrawer.h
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

/*
 * cMiniMapDrawer.h
 *
 *  Created on: 20-okt-2010
 *      Author: Stefan
 */

#pragma once

#include "utils/GraphicsID.hpp"

#include <array>

// #include "gameobjects/map/cMap.h"
// #include "gameobjects/map/cMapCamera.h"
#include "utils/cRectangle.h"
#include "utils/AudioID.hpp"
#include "utils/Color.hpp"
#include "controls/sMouseEvent.h"


class cMap;
class MapGeometry;
class cMapCamera;
class cPlayer;
class Texture;
class GameContext;
class cGameSettings;
class Graphics;
class SDLDrawer;
class cGameObjectContext;
class cInfoContext;
class cMouse;
class AudioContext;
struct sGameServices;

// the BuildingListItemState
enum eMinimapStatus {
    NOTAVAILABLE, // show logo / no radar available
    POWERUP,      // powering up (radar available & enough power)
    RENDERMAP,    // map is rendering (radar available & enough power)
    POWERDOWN,    // powering down (radar available & not enough power)
    LOWPOWER,     // map is not rendered (radar available & not enough power)
};

class cMiniMapDrawer {
public:
    explicit cMiniMapDrawer(GameContext *ctx, cGameSettings *settings, cMap *map, cPlayer *player, cMapCamera *mapCamera);
    cMiniMapDrawer() = delete;
    ~cMiniMapDrawer();

    void draw();

    void drawStaticFrame();

    // in-between solution until we have a proper combat state object
    void init();

    void think();

    bool isMouseOver();

    void setPlayer(cPlayer *thePlayer);

    void onNotifyMouseEvent(const s_MouseEvent &event);

    void serviceInit(sGameServices* services);

protected:

    void drawTerrain();
    void drawViewPortRectangle();
    void drawUnitsAndStructures(bool playerOnly) const;

    Color getRGBColorForTerrainType(int terrainType);

    int getMapHeightInPixels() const;
    int getMapWidthInPixels() const;

private:
    void onMouseAt(const s_MouseEvent &event);
    void onMousePressedLeft(const s_MouseEvent &event);
    void onMousePressedRight(const s_MouseEvent &event);
    void onMouseClickedLeft(const s_MouseEvent &event);
    void updateMouseCursor();
    void cleanDrawTerrain() const;
    int getMouseCell(int mouseX, int mouseY);

    bool m_isMouseOver;

    //@mira : where is map ? Where is this initialisation ?
    cMap *m_map = nullptr;	// the minimap drawer reads data from here
    MapGeometry *m_mapGeometry = nullptr;
    cPlayer *m_player = nullptr;	// the player used as 'context' (ie, for drawing the rectangle / viewport on the minimap)
    cMapCamera *m_mapCamera = nullptr;
    GameContext* m_ctx = nullptr;
    cGameObjectContext* m_objects = nullptr;
    cInfoContext* m_infos = nullptr;
    cMouse* m_mouse = nullptr;
    AudioContext* m_audioContext = nullptr;
    audioID m_radarSound = audioID::invalid;
    cRectangle m_RectMinimap; // the minimap (map) itself
    cRectangle m_RectFullMinimap; // the total space it could take
    Texture *m_mipMapTex;
    Graphics *m_gfxinter;
    SDLDrawer *m_sdlDrawer;

    cGameSettings *m_settings;
    eMinimapStatus m_status;

    int m_iStaticFrame; // frame counter of the static animation, 0 = none
    int m_iTrans;							// transparancy

    // the top left coordinates for the minimap
    int m_drawX, m_drawY;
    int m_centerX, m_centerY; // the center of the minimap

    // bool isBigMap;
    float m_factorZoom = 1.f; // factor to zoom the minimap, based on the map size and the minimap size
private:
    // graphics resolved once from the pack
    std::array<TextureID, 21> m_staticFrames;
};
