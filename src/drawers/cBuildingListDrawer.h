/**
 * @file cBuildingListDrawer.h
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
#include "gameobjects/structures/StructureID.hpp"

#include <array>

class cTextDrawer;
class cGameObjectContext;
#include "observers/cInputObserver.h"
#include "sidebar/cBuildingList.h"

class cPlayer;
class GameContext;
class Graphics;
class SDLDrawer;
class cInfoContext;
class cGameSettings;
class cMouse;
struct sGameServices;

class cBuildingListDrawer : cInputObserver {

public:
    explicit cBuildingListDrawer(const GameContext *ctx, cPlayer *player);

    void serviceInit(sGameServices* services);

    void onNotifyMouseEvent(const s_MouseEvent &event) override;
    void onNotifyKeyboardEvent(const cKeyboardEvent &event) override;

    void drawList(cBuildingList *list, int listIDToDraw);
    void drawButtonHoverRectangle(cBuildingList *list);
    void drawButton(cBuildingList *list, bool pressed);

    cBuildingListItem *isOverItemCoordinates(cBuildingList *list, int x, int y);

    int getDrawX();
    int getDrawY();

    void setPlayer(cPlayer *player);

protected:

private:
    // the list to draw
    cTextDrawer* m_gameTextDrawer = nullptr;
    cTextDrawer* m_smallTextDrawer = nullptr;
    Graphics* m_gfxinter = nullptr;
    SDLDrawer* m_sdlDrawer = nullptr;

    cPlayer *m_player;
    cInfoContext* m_infos = nullptr;
    cGameSettings* m_settings = nullptr;
    cMouse* m_mouse = nullptr;
    cGameObjectContext *m_objects = nullptr;

    bool m_renderListIds;

    void drawStructureSize(structureID structureId, int x, int y);
    void drawMaxBuilt(int x, int y, int width, int height);
    void drawList(cBuildingList *list, bool shouldDrawStructureSize);
    void drawListWithStructures(cBuildingList *list);		// used for const yard
    void drawListWithUnitsOrAbilities(cBuildingList *list); // used for units or palace / starport

    bool isOverItemCoordinates_Boolean(int x, int y, int drawX, int drawY);

    void onKeyHold(const cKeyboardEvent &event);

    void onKeyPressed(const cKeyboardEvent &event);
private:
    // graphics resolved once from the pack
    std::array<TextureID, 32> m_progressFrames;
private:
    // graphics resolved once from the pack
    TextureID m_texProgressfix = TextureID::invalid;
    TextureID m_texReady01 = TextureID::invalid;
    TextureID m_texReady02 = TextureID::invalid;
    TextureID m_texProgressna = TextureID::invalid;
    TextureID m_texGrid1x1 = TextureID::invalid;
    TextureID m_texGrid2x2 = TextureID::invalid;
    TextureID m_texGrid3x2 = TextureID::invalid;
    TextureID m_texGrid3x3 = TextureID::invalid;
    TextureID m_texGrid0x0 = TextureID::invalid;
};
