/**
 * @file cSetupSkirmishState.cpp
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

#include "include/PerfLog.hpp"
#include "gamestates/cSetupSkirmishState.h"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/map/TerrainTypes.hpp"

#include "controls/eKeyAction.h"
#include "controls/cMouse.h"
#include "drawers/SDLDrawer.hpp"
#include "drawers/cTextDrawer.h"
#include "managers/cDrawManager.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/map/cMapEditor.h"
#include "gameobjects/map/cRandomMapGenerator.h"
#include "gameobjects/map/cPreviewMaps.h"
#include "gameobjects/map/SkirmishMapText.hpp"
#include "gameobjects/players/brains/cPlayerBrainSandworm.h"
#include "gameobjects/players/brains/cPlayerBrainSkirmish.h"
#include "gameobjects/players/brains/superweapon/cPlayerBrainFremenSuperWeapon.h"
#include "gameobjects/players/cPlayer.h"
#include "utils/Log.h"
#include "utils/Graphics.hpp"
#include "utils/RNG.hpp"
#include "context/GameContext.hpp"
#include "context/AudioContext.hpp"
#include "context/GraphicsContext.hpp"
#include "context/cGameObjectContext.h"
#include "game/GameStateTransition.hpp"
#include "game/ScenarioFlow.hpp"
#include "game/cScreenFader.h"
#include "game/cGameConditionChecker.h"
#include "include/sDataCampaign.h"
#include "gameobjects/units/cUnits.h"
#include "include/Texture.hpp"
#include "gui/GuiButton.h"
#include "gui/GuiWindow.h"

#include <algorithm>
#include <format>
#include <utility>
#include <vector>
#include "include/cAssert.h"

#include "config.h"
#include "context/TextContext.hpp"
#include "game/cGameSettings.h"
#include "gamestates/cGameState.h"
#include "include/sGameServices.h"
#include "include/eGameState.h"
#include "gameobjects/units/UnitTypeID.hpp"

static bool mouse_within_rect(cMouse* mouse, int x, int y, int width, int height)
{
    return ((mouse->getX() >= x && mouse->getX() < (x + width))
            && (mouse->getY() >= y && mouse->getY() <= (y + height)));
}

cSetupSkirmishState::cSetupSkirmishState(sGameServices* services, cPreviewMaps* previewMaps,s_DataCampaign* dataCompaign) :
    cGameState(services),
    m_textDrawer(m_ctx->getTextContext()->getBeneTextDrawer()),
    m_settings(services->settings),
    m_scenarioFlow(services->scenarioFlow),
    m_eventEmitter(services->eventEmitter),
    m_audioContext(m_ctx->getAudioContext()),
    m_stateTransitions(services->stateTransitions),
    m_mapCamera(services->mapCamera),
    m_gameConditionChecker(services->gameConditionChecker),
    m_screenFader(services->screenFader),
    m_objects(services->objects),
    m_services(services),
    m_dataCampaign(dataCompaign),
    m_previewMaps(previewMaps),
    m_gfxinter(m_ctx->getGraphicsContext()->gfxinter.get())
{
    d2tm_assert(m_textDrawer != nullptr);
    d2tm_assert(m_settings != nullptr);
    d2tm_assert(m_scenarioFlow != nullptr);
    d2tm_assert(m_eventEmitter != nullptr);
    d2tm_assert(m_audioContext != nullptr);
    d2tm_assert(m_stateTransitions != nullptr);
    d2tm_assert(m_screenFader != nullptr);
    d2tm_assert(m_objects != nullptr);
    d2tm_assert(m_dataCampaign != nullptr);
    d2tm_assert(m_gfxinter != nullptr);
    for (int i = 0; i < MAX_PLAYERS; i++) {
        s_SkirmishPlayer &sSkirmishPlayer = skirmishPlayer[i];
        // index 0 == human player, but to keep our lives sane we don't change the index.

        // player 0 (HUMAN) is always playing,
        sSkirmishPlayer.bHuman = i == HUMAN;

        // and 1 additional AI is minimally required to play
        sSkirmishPlayer.bPlaying = (i <= 1);

        // just some defaults
        sSkirmishPlayer.startingUnits = 3;
        sSkirmishPlayer.iCredits = 2500;
        sSkirmishPlayer.iHouse = houseID::GENERALHOUSE; // random house
        sSkirmishPlayer.team = (i + 1); // all different team
    }

    iStartingPoints = 2;
    iSkirmishMap = -1;
    mapStartingIndexToDisplay = 0;

    randomMapGenerator = std::make_unique<cRandomMapGenerator>();
    generateRandomMap();

    m_mouse = services->mouse;
    d2tm_assert(m_mouse != nullptr);
    d2tm_assert(m_mapCamera != nullptr);
    d2tm_assert(m_gameConditionChecker != nullptr);

    spawnWorms = 2;
    techLevel = 9;
    spawnBlooms = true;
    detonateBlooms = true;

    auto theme = cGuiThemeBuilder().light().build();

    // Colors
    colorDarkishBorder = theme.borderLight;
    colorDarkerYellow = theme.textDarkColor;
    colorDisabled = theme.disabledTextColor;
    colorLightBackground = theme.fillColor;
    colorOtherBorder = theme.borderDark;

    // Basic coordinates
    topBarHeight = 25;
    previewMapHeight = 129;
    previewMapWidth = 129;
    widthOfRightColumn = 300;
    mapItemButtonHeight = 175;
    mapItemButtonWidth = 145;

    // Screen
    screen_x = m_settings->getScreenW();
    screen_y = m_settings->getScreenH();

    // Rectangles for GUI interaction
    int topBarWidth = screen_x + 4;

    // title box
    topBar = cRectangle(-1, -1, topBarWidth, topBarHeight);

    // Players title bar
    int widthOfSidebar = widthOfRightColumn + 2;
    int playerTitleBarWidth = screen_x - widthOfSidebar;
    int playerTitleBarHeight = topBarHeight;
    int playerTitleBarX = 0;
    int playerTitleBarY = topBarHeight-1;
    playerTitleBar = cRectangle(playerTitleBarX, playerTitleBarY, playerTitleBarWidth, playerTitleBarHeight);

    // this is the box at the right from the Player list
    int topRightBoxWidth = widthOfSidebar;
    int topRightBoxHeight = playerTitleBarHeight + previewMapHeight+playerTitleBarHeight;
    int topRightBoxX = screen_x - topRightBoxWidth;
    int topRightBoxY = topBarHeight-1;
    topRightBox = cRectangle(topRightBoxX, topRightBoxY, topRightBoxWidth, topRightBoxHeight);

    // player list
    int playerListBarWidth = playerTitleBarWidth;
    int playerListBarHeight = playerTitleBarHeight + previewMapHeight;
    int playerListBarX = 0;
    int playerListBarY = playerTitleBarY + topBarHeight;
    playerList = cRectangle(playerListBarX, playerListBarY, playerListBarWidth, playerListBarHeight);

    // map list

    // title bar
    int mapListFrameX = 0;
    int mapListFrameY = playerListBarY + playerListBarHeight;
    int mapListFrameHeight = topBarHeight;

    // rectangle for map list
    mapListTitle = cRectangle(mapListFrameX, mapListFrameY, playerTitleBarWidth, mapListFrameHeight);
    cRectangle previousMaps(mapListFrameX + 4, mapListFrameY, 60, mapListFrameHeight);
    cRectangle nextMaps(mapListFrameX + playerTitleBarWidth - 48, mapListFrameY, 50, mapListFrameHeight);

    // preview map
    int previewMapFrameX = screen_x - widthOfSidebar;
    int previewMapFrameY = playerListBarY + playerListBarHeight;
    int previewMapFrameWidth = widthOfSidebar;
    int previewMapFrameHeight = topBarHeight;
    previewMapTitle = cRectangle(previewMapFrameX, previewMapFrameY,previewMapFrameWidth, previewMapFrameHeight);

    // actual list of maps
    int mapListTopY = mapListTitle.getY() + mapListTitle.getHeight();

    int previewMapY = playerListBarY + playerListBarHeight + previewMapFrameHeight;
    int previewMapX = (screen_x - widthOfSidebar);
    int heightOfRightColumn = screen_y - (playerListBarHeight + previewMapFrameHeight);
    previewMap = cRectangle(previewMapX, previewMapY, widthOfRightColumn + 2, heightOfRightColumn);
    previewMapRect = cRectangle(previewMap.getX()+23, previewMap.getY()+23, 256, 256);

    selectArea = cRectangle(0, mapListTopY, screen_x -widthOfRightColumn-2, screen_y-topBarHeight-mapListTopY);

    // Frames, drawn as GuiWindows: light (theme), dark with light borders, dark with white borders
    GuiTheme darkPanelTheme = theme;
    darkPanelTheme.fillColor = theme.background;
    darkPanelTheme.borderDark = theme.borderLight;

    GuiTheme playerPanelTheme = darkPanelTheme;
    playerPanelTheme.borderLight = Color::White;
    playerPanelTheme.borderDark = Color::White;

    auto createPanel = [this](const cRectangle &rect, const GuiTheme &panelTheme) {
        auto panel = std::make_unique<GuiWindow>(m_sdlDrawer, rect, m_textDrawer);
        panel->setTheme(panelTheme);
        return panel;
    };
    m_panels.push_back(createPanel(topBar, theme));
    m_panels.push_back(createPanel(playerTitleBar, playerPanelTheme));
    m_panels.push_back(createPanel(playerList, playerPanelTheme));
    m_panels.push_back(createPanel(topRightBox, theme));
    m_panels.push_back(createPanel(mapListTitle, darkPanelTheme));
    m_panels.push_back(createPanel(previewMapTitle, darkPanelTheme));
    m_panels.push_back(createPanel(previewMap, darkPanelTheme));
    m_panels.push_back(createPanel(selectArea, darkPanelTheme));
    m_bottomBar = createPanel(cRectangle(-1, screen_y - topBarHeight, screen_x + 2, topBarHeight + 2), theme);

    int margin = 10;

    maxMapsInSelectAreaHorizontally = selectArea.getWidth() / (mapItemButtonWidth+margin);
    maxMapsInSelectAreaVertically = selectArea.getHeight() / (mapItemButtonHeight+5);
    maxMapsInSelectArea = maxMapsInSelectAreaHorizontally * maxMapsInSelectAreaVertically;

    nextFunction = [this]() {
        // Go to the next map
        int intendedNextStartIndex = mapStartingIndexToDisplay + maxMapsInSelectArea;
        if (intendedNextStartIndex <= m_previewMaps->getMapCount()) {
            mapStartingIndexToDisplay = intendedNextStartIndex;
        }
    };
    previousFunction = [this]() {
        // Go back to the previous map
        if (mapStartingIndexToDisplay > 0) {
            mapStartingIndexToDisplay -= maxMapsInSelectArea;
        }
    };

    nextMapButton = GuiButtonBuilder()
        .withRect(nextMaps)
        .withLabel("Next")
        .withTextDrawer(m_textDrawer)
        .withRenderer(m_sdlDrawer)
        .withTheme(theme)
        .withKind(GuiRenderKind::TRANSPARENT_WITHOUT_BORDER)
        .onClick(nextFunction)
        .build();

    previousMapButton = GuiButtonBuilder()
            .withRect(previousMaps)
            .withLabel("Previous")
            .withTextDrawer(m_textDrawer)
            .withRenderer(m_sdlDrawer)
            .withTheme(theme)
            .withKind(GuiRenderKind::TRANSPARENT_WITHOUT_BORDER)
            .onClick(previousFunction)
            .build();

    // Top right skirmish game properties:

    // Starting positions
    int startPointsX = screen_x - widthOfRightColumn;
    int startPointsY = topBarHeight + 6;
    int startPointHitBoxWidth = 130;
    int startPointHitBoxHeight = 16;
    startPointsRect = cRectangle(startPointsX, startPointsY, startPointHitBoxWidth, startPointHitBoxHeight);

    // Worms
    int wormsX = screen_x - widthOfRightColumn;
    int wormsY = startPointsY + 32;
    int wormsHitBoxWidth = 130;
    int wormsHitBoxHeight = 16;
    wormsRect = cRectangle(wormsX, wormsY, wormsHitBoxWidth, wormsHitBoxHeight);

    // Spice Blooms
    int bloomsX = screen_x - widthOfRightColumn;
    int bloomsY = wormsY + 32;
    int bloomsHitBoxWidth = 130;
    int bloomsHitBoxHeight = 16;
    bloomsRect = cRectangle(bloomsX, bloomsY, bloomsHitBoxWidth, bloomsHitBoxHeight);

    int detonateX = screen_x - widthOfRightColumn;
    int detonateY = bloomsY + 32;
    int detonateHitBoxWidth = 130;
    int detonateHitBoxHeight = 16;
    detonateBloomsRect = cRectangle(detonateX, detonateY, detonateHitBoxWidth, detonateHitBoxHeight);

    int techLevelX = screen_x - widthOfRightColumn;
    int techLevelY = detonateY + 32;
    int techLevelHitBoxWidth = 130;
    int techLevelHitBoxHeight = 16;
    techLevelRect = cRectangle(techLevelX, techLevelY, techLevelHitBoxWidth, techLevelHitBoxHeight);

    const int btnHPad = 8;
    const int btnVPad = 2;
    const int btnHeight = topBarHeight - (btnVPad * 2);

    int backButtonWidth = m_textDrawer->getTextLength("Back") + btnHPad;
    int backButtonY = screen_y - topBarHeight + btnVPad;
    int backButtonX = 0;
    cRectangle backButtonRect(backButtonX, backButtonY, backButtonWidth, btnHeight);
    backButton = GuiButtonBuilder()
            .withRect(backButtonRect)
            .withLabel("Back")
            .withTextDrawer(m_textDrawer)
            .withRenderer(m_sdlDrawer)
            .withTheme(theme)
            .withKind(GuiRenderKind::OPAQUE_WITH_BORDER)
            .onClick([this]() {
                m_stateTransitions->setNextStateWithFade(eGameState::MENU);
            })
            .build();

    const int btnGap = 15;
    const int bottomY = screen_y - topBarHeight + btnVPad;

    // Right group: [Surprise me] [START]
    int startButtonWidth = m_textDrawer->getTextLength("Start") + btnHPad;
    int startButtonX = screen_x - startButtonWidth;
    cRectangle startButtonRect = cRectangle(startButtonX, bottomY, startButtonWidth, btnHeight);
    startButton = GuiButtonBuilder()
            .withRect(startButtonRect)
            .withLabel("Start")
            .withTextDrawer(m_textDrawer)
            .withRenderer(m_sdlDrawer)
            .withTheme(theme)
            .withKind(GuiRenderKind::OPAQUE_WITH_BORDER)
            .onClick([this]() {
                if (m_previewMaps->isValidMap(iSkirmishMap)) {
                    prepareSkirmishGameToPlayAndTransitionToCombatState(iSkirmishMap);
                }
            })
            .build();

    int surpriseMeButtonWidth = m_textDrawer->getTextLength("Surprise me") + btnHPad;
    int surpriseMeButtonX = startButtonX - btnGap - surpriseMeButtonWidth;
    cRectangle surpriseMeButtonRect = cRectangle(surpriseMeButtonX, bottomY, surpriseMeButtonWidth, btnHeight);
    surpriseMeButton = GuiButtonBuilder()
            .withRect(surpriseMeButtonRect)
            .withLabel("Surprise me")
            .withTextDrawer(m_textDrawer)
            .withRenderer(m_sdlDrawer)
            .withTheme(theme)
            .withKind(GuiRenderKind::OPAQUE_WITH_BORDER)
            .onClick([this]() { surpriseMe(); })
            .build();

    // Center group: [New Map] [Modify]
    int newMapButtonWidth = m_textDrawer->getTextLength("New Map") + btnHPad;
    int modifyButtonWidth = m_textDrawer->getTextLength("Modify") + btnHPad;
    int centerGroupWidth = newMapButtonWidth + btnGap + modifyButtonWidth;
    int centerGroupX = screen_x / 2 - centerGroupWidth / 2;
    cRectangle newMapButtonRect = cRectangle(centerGroupX, bottomY, newMapButtonWidth, btnHeight);
    newMapButton = GuiButtonBuilder()
            .withRect(newMapButtonRect)
            .withLabel("New Map")
            .withTextDrawer(m_textDrawer)
            .withRenderer(m_sdlDrawer)
            .withTheme(theme)
            .withKind(GuiRenderKind::OPAQUE_WITH_BORDER)
            .onClick([this]() {
                m_stateTransitions->setNextStateWithFade(eGameState::NEW_MAP_EDITOR);
            })
            .build();

    int modifyButtonX = centerGroupX + newMapButtonWidth + btnGap;
    cRectangle modifyButtonRect = cRectangle(modifyButtonX, bottomY, modifyButtonWidth, btnHeight);
    modifyButton = GuiButtonBuilder()
            .withRect(modifyButtonRect)
            .withLabel("Modify")
            .withTextDrawer(m_textDrawer)
            .withRenderer(m_sdlDrawer)
            .withTheme(theme)
            .withKind(GuiRenderKind::OPAQUE_WITH_BORDER)
            .onClick([this]() {
                if (iSkirmishMap > -1) {
                    m_scenarioFlow->loadMapFromEditor(iSkirmishMap);
                    m_stateTransitions->fadeOut();
                }
            })
            .build();

    m_texBmpUnknownmap = m_gfxinter->getTextureID("BMP_UNKNOWNMAP");
}

cSetupSkirmishState::~cSetupSkirmishState()
{
    // Smart pointers handle cleanup
}

bool cSetupSkirmishState::guiDrawFrame(int x, int y, int width, int height) const
{
    cRectangle rect = cRectangle(x, y, width, height);
    m_sdlDrawer->gui_DrawRect(rect, colorLightBackground, colorDarkishBorder, colorOtherBorder);
    return mouse_within_rect(m_mouse, x, y, width, height);
}

bool cSetupSkirmishState::guiDrawFramePressed(int x1, int y1, int width, int height) const
{
    m_sdlDrawer->renderRectFillColor(x1, y1, width, height, colorLightBackground);
    m_sdlDrawer->renderRectColor(x1, y1, width, height, colorOtherBorder);

    int endX = (x1+width)-1;
    int endY = (y1+height)-1;
    // lines to darken the right sides
    m_sdlDrawer->renderLine(endX, y1, endX, endY, colorDarkishBorder);
    m_sdlDrawer->renderLine(x1, endY, endX, endY, colorDarkishBorder);

    return mouse_within_rect(m_mouse, x1, y1, width, height);
}

void cSetupSkirmishState::thinkFast()
{
}

void cSetupSkirmishState::draw() const
{
    // Draw the frames: title bar, player list, "Startpoints" box, map list and preview
    for (const auto &panel : m_panels) {
        panel->draw();
    }

    // Titles in the frames
    m_textDrawer->drawTextCentered("Skirmish", 4);
    m_textDrawer->drawTextCentered("Maps", mapListTitle.getX(), mapListTitle.getWidth(), mapListTitle.getY() + 4, Color::Yellow);
    m_textDrawer->drawTextCentered("Preview", previewMapTitle.getX(), previewMapTitle.getWidth(), previewMapTitle.getY() + 4, Color::Yellow);
    ///////
    /// DRAW PREVIEW MAP
    //////

    // iSkirmishMap holds an index of which map to load, where index 0 means random map generated, although
    // this is only meaningful for rendering, the loading (more below) of that map does not care if it is
    // randomly generated or not.
    drawPreviewMapAndMore(previewMapRect);

    drawStartPoints(iStartingPoints, startPointsRect);

    drawWorms(wormsRect);
    drawBlooms(bloomsRect);

    drawDetonateBlooms(detonateBloomsRect);
    drawTechLevel(techLevelRect);
    drawMapList(selectArea);

    // Header text for players
    m_textDrawer->drawText(4, 25, "Player      House      Credits       Units    Team");

    // draw players who will be playing ;)
    for (int p = 0; p < (AI_WORM - 1); p++) {
        const int iDrawY = playerList.getY() + 4 + (p * 22);
        const int iDrawX = 4;

        const s_SkirmishPlayer &sSkirmishPlayer = skirmishPlayer[p];

        if (p < iStartingPoints) {
            // player playing or not
            cRectangle brainRect = cRectangle(iDrawX, iDrawY, 73, 16);
            drawPlayerBrain(sSkirmishPlayer, brainRect);
            if (p == HUMAN && m_spectator) continue; // a watcher has nothing to set up

            // HOUSE
            const int houseX = 74;
            const int houseY = iDrawY;
            cRectangle houseRec = cRectangle(houseX, houseY, 76, 16);

            drawHouse(sSkirmishPlayer, houseRec);

            // Credits
            const int creditsX = 174;
            const int creditsY = iDrawY;
            cRectangle creditsRect = cRectangle(creditsX, creditsY, 56, 16);

            drawCredits(sSkirmishPlayer, creditsRect);

            // Units
            const int startingUnitsX = 272;
            const int startingUnitsY = iDrawY;
            cRectangle startingUnitsRect = cRectangle(startingUnitsX, startingUnitsY, 21, 16);
            drawStartingUnits(sSkirmishPlayer, startingUnitsRect);

            // Credits
            const int teamsX = 340;
            const int teamsY = iDrawY;
            cRectangle teamsRect = cRectangle(teamsX, teamsY, 21, 16);
            drawTeams(sSkirmishPlayer, teamsRect);
        }
    }

    m_bottomBar->draw();

    // For now in draw function
    startButton->setEnabled(iSkirmishMap > -1);
    modifyButton->setEnabled(iSkirmishMap > -1);

    backButton->draw();
    startButton->draw();
    modifyButton->draw();
    newMapButton->draw();
    surpriseMeButton->draw();
    nextMapButton->draw();
    previousMapButton->draw();

    // MOUSE
    m_mouse->draw();
}

void cSetupSkirmishState::drawTeams(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &teamsRect) const
{
    Color textColor = getTextColorForRect(sSkirmishPlayer, teamsRect);
    m_textDrawer->drawText(teamsRect.getX(), teamsRect.getY(), textColor, std::format("{}", sSkirmishPlayer.team));
}

void cSetupSkirmishState::drawStartingUnits(const s_SkirmishPlayer &sSkirmishPlayer,
        const cRectangle &startingUnitsRect) const
{

    Color textColor = getTextColorForRect(sSkirmishPlayer, startingUnitsRect);
    m_textDrawer->drawText(startingUnitsRect.getX(), startingUnitsRect.getY(), textColor,
                        std::format("{}", sSkirmishPlayer.startingUnits));
}

void cSetupSkirmishState::drawCredits(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &creditsRect) const
{
    Color textColor = getTextColorForRect(sSkirmishPlayer, creditsRect);
    m_textDrawer->drawText(creditsRect.getX(), creditsRect.getY(), textColor, std::format("{}", sSkirmishPlayer.iCredits));
}

Color cSetupSkirmishState::getTextColorForRect(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &rect) const
{
    if (rect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
        Color colorSelectedRedFade = m_screenFader->getColorFadeSelected(255, 0, 0);
        Color colorDisabledFade = m_screenFader->getColorFadeSelected(128, 128, 128);
        return sSkirmishPlayer.bPlaying ? colorSelectedRedFade : colorDisabledFade;
    }

    if (sSkirmishPlayer.bHuman) { // should be redundant when player is always m_playing?
        return Color::White;
    }

    return sSkirmishPlayer.bPlaying ? Color::White : colorDisabled;
}

void cSetupSkirmishState::drawHouse(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &houseRec) const
{
    Color textColor = getTextColorForRect(sSkirmishPlayer, houseRec);
    const std::string &cPlayerHouseString = cPlayer::getHouseNameForId(sSkirmishPlayer.iHouse);
    const char *cHouse = sSkirmishPlayer.iHouse != houseID::GENERALHOUSE ? cPlayerHouseString.c_str() : "Random";
    m_textDrawer->drawText(houseRec.getX(), houseRec.getY(), textColor, cHouse);
}

void cSetupSkirmishState::drawPlayerBrain(const s_SkirmishPlayer &sSkirmishPlayer, const cRectangle &brainRect) const
{
    if (sSkirmishPlayer.bHuman) {
        m_textDrawer->drawText(brainRect.getX(), brainRect.getY(), m_spectator ? "Watch" : "Human");
    }
    else {
        Color textColor = getTextColorForRect(sSkirmishPlayer, brainRect);
        m_textDrawer->drawText(brainRect.getX(), brainRect.getY(), textColor, "  CPU");
    }
}

void cSetupSkirmishState::drawStartPoints(int iStartingPoints, const cRectangle &startPoints) const
{
    Color textColor = Color::White;
    if (iSkirmishMap == 0) { // random map selected
        if (startPoints.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
            textColor = Color::Red;
        }
    }
    else {
        textColor = colorDisabled;
    }

    m_textDrawer->drawText(startPoints.getX(), startPoints.getY(), textColor,std::format("Startpoints: {}",iStartingPoints));
}

void cSetupSkirmishState::drawPreviewMapAndMore(const cRectangle &previewMapRect) const
{
    if (iSkirmishMap > -1) {
        s_PreviewMap *selectedMap = m_previewMaps->getMap(iSkirmishMap);
        PreviewMapView *selectedView = m_previewMaps->getView(iSkirmishMap);
        // Render skirmish map as-is (pre-loaded map)
        if (iSkirmishMap > 0) {
            if (selectedMap->name[0] != '\0') {
                if (selectedView->terrain) {
                    cRectangle dst;
                    if (selectedView->previewTex->w > selectedView->previewTex->h) {
                        dst = cRectangle(previewMapRect.getX(), previewMapRect.getY(),
                                         previewMapRect.getWidth(), previewMapRect.getWidth() * selectedView->previewTex->h / selectedView->previewTex->w);
                    }
                    else {
                        dst = cRectangle(previewMapRect.getX(), previewMapRect.getY(),
                                         previewMapRect.getHeight() * selectedView->previewTex->w / selectedView->previewTex->h, previewMapRect.getHeight());

                    }
                    m_sdlDrawer->renderStrechFullSprite(selectedView->previewTex, dst);
                }
            }
        }
        else {
            // render the 'random generated skirmish map'
            cRectangle dst = cRectangle(previewMapRect.getX(), previewMapRect.getY(),previewMapRect.getWidth(), previewMapRect.getWidth());            // when mouse is hovering, draw it, else do not
            if (previewMapRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
                    m_sdlDrawer->renderStrechFullSprite(selectedView->previewTex, dst);
            } else {
                m_sdlDrawer->renderStrechFullSprite(m_gfxinter->getTexture(m_texBmpUnknownmap), dst);
            }
        }
        m_textDrawer->drawText(previewMapRect.getX() + 4, previewMapRect.getY() + previewMapRect.getHeight() + 16,
                            Color::Yellow, std::format("Name: {}", selectedMap->name));
        m_textDrawer->drawText(previewMapRect.getX() + 4, previewMapRect.getY() + previewMapRect.getHeight() + 32+8,
                            Color::White, std::format("Author: {}", selectedMap->author));
        m_textDrawer->drawText(previewMapRect.getEndX() -50, previewMapRect.getY() + previewMapRect.getHeight() + 16,
                            colorDarkerYellow, std::format("{}", m_previewMaps->getMapSize(iSkirmishMap)));
        m_textDrawer->drawText(previewMapRect.getX() + 4, previewMapRect.getY() + previewMapRect.getHeight() + 32+30,
                            Color::White, std::format("{}", selectedMap->description));
    }
}

void cSetupSkirmishState::drawDetonateBlooms(const cRectangle &detonateBloomsRect) const
{
    if (spawnBlooms) {
        Color textColor = detonateBloomsRect.isPointWithin(m_mouse->getX(), m_mouse->getY()) ? Color::Red : Color::White;
        m_textDrawer->drawText(detonateBloomsRect.getX(), detonateBloomsRect.getY(), textColor,
                            std::format("Auto-detonate : {}", detonateBlooms ? "YES" : "NO"));
    }
    else {
        m_textDrawer->drawText(detonateBloomsRect.getX(), detonateBloomsRect.getY(), colorDisabled, "Auto-detonate : -");
    }
}

void cSetupSkirmishState::drawBlooms(const cRectangle &bloomsRect) const
{
    Color textColor = bloomsRect.isPointWithin(m_mouse->getX(), m_mouse->getY()) ? Color::Red : Color::White;
    m_textDrawer->drawText(bloomsRect.getX(), bloomsRect.getY(), textColor,
                        std::format("Spice blooms : {}", spawnBlooms ? "YES" : "NO"));
}

void cSetupSkirmishState::drawWorms(const cRectangle &wormsRect) const
{
    Color textColor = wormsRect.isPointWithin(m_mouse->getX(), m_mouse->getY()) ? Color::Red : Color::White;
    m_textDrawer->drawText(wormsRect.getX(), wormsRect.getY(), textColor,
                        std::format("Worms? : {}", spawnWorms));
}

void cSetupSkirmishState::drawTechLevel(const cRectangle &techLevelRect) const
{
    Color textColor = techLevelRect.isPointWithin(m_mouse->getX(), m_mouse->getY()) ? Color::Red : Color::White;
    m_textDrawer->drawText(techLevelRect.getX(), techLevelRect.getY(), textColor,
                        std::format("TechLevel : {}", techLevel));
}

std::vector<unitTypeID> cSetupSkirmishState::getEligibleStartingUnitTypes(int forTechLevel) const
{
    // Minimum tech level required for each starting-unit type, matching the
    // structure prerequisites (cBuildingListUpdater) and unit upgrade tech
    // levels (cInfoContextCreator) that gate building these units in skirmish
    // mode. The random starting-unit draw uses unit types 0..11; keep in sync.
    static const struct { unitTypeID unitType; int minTechLevel; } eligibility[] = {
        { unitTypeID::SOLDIER,    2 },  // base infantry: BARRACKS (techLevel >= 2)
        { unitTypeID::TROOPER,    2 },  // base infantry: WOR (techLevel >= 2)
        { unitTypeID::INFANTRY,   3 },  // upgradeTypeID::BARRACKS_INFANTRY (techLevel 3)
        { unitTypeID::TROOPERS,   3 },  // upgradeTypeID::WOR_TROOPERS (techLevel 3)
        { unitTypeID::TRIKE,      3 },  // LIGHTFACTORY (techLevel >= 3)
        { unitTypeID::RAIDER,     3 },  // LIGHTFACTORY (techLevel >= 3)
        { unitTypeID::QUAD,       3 },  // upgradeTypeID::LIGHTFCTRY_QUAD (techLevel 3)
        { unitTypeID::TANK,       4 },  // HEAVYFACTORY (techLevel >= 4)
        { unitTypeID::LAUNCHER,   5 },  // upgradeTypeID::HEAVYFCTRY_LAUNCHER (techLevel 5)
        { unitTypeID::SIEGETANK,  6 },  // upgradeTypeID::HEAVYFCTRY_SIEGETANK (techLevel 6)
        { unitTypeID::DEVASTATOR, 7 },  // special heavy units (techLevel >= 7)
        { unitTypeID::DEVIATOR,   7 },  // special heavy units (techLevel >= 7)
    };

    std::vector<unitTypeID> eligible;
    for (const auto &entry : eligibility) {
        if (forTechLevel >= entry.minTechLevel) {
            eligible.push_back(entry.unitType);
        }
    }

    // Always guarantee at least one selectable type so the spawn loop can
    // terminate even at the lowest tech level.
    if (eligible.empty()) {
        eligible.push_back(unitTypeID::SOLDIER);
    }

    return eligible;
}

void cSetupSkirmishState::prepareSkirmishGameToPlayAndTransitionToCombatState(int iSkirmishMap)
{
    s_PreviewMap *selectedMap = m_previewMaps->getMap(iSkirmishMap);
    std::string previewError;
    m_previewMaps->setPlayedMapText(skirmishMapToText(*selectedMap, previewError));
    if (!previewError.empty()) {
        Logger::warn(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "No map preview for GET_MAPS: {}", previewError);
    }

    // this needs to be before setupPlayers :/
    m_dataCampaign->mission = techLevel;

    m_scenarioFlow->setupPlayers();

    // Starting skirmish mode
    m_settings->setSkirmish(true);
    m_settings->setSpectator(m_spectator);

    /* set up starting positions */
    std::vector<int> iStartPositions;
    int startCellsOnSkirmishMap = 0;
    for (int s = 0; s < 5; s++) {
        int startPosition = selectedMap->iStartCell[s];
        if (startPosition < 0) continue;
        iStartPositions.push_back(startPosition);
    }

    startCellsOnSkirmishMap = iStartPositions.size();

    // REGENERATE MAP DATA FROM INFO
    m_objects->getMap()->init(selectedMap->width, selectedMap->height);

    auto mapEditor = cMapEditor(m_objects->getMap());
    for (int c = 0; c < m_objects->getMap()->getMaxCells(); c++) {
        mapEditor.createCell(c, selectedMap->terrainType[c], 0);
    }
    mapEditor.smoothMap();

    // converts a Bloom=/Field= value to a map cell: a raw index into the bordered map (like StartCell), or a random sand cell for RANDOM_CELL
    // returns -1 when there is no valid cell
    auto resolveCell = [&](int value) {
        if (value == RANDOM_CELL) {
            const std::vector<int> sandCells = m_objects->getMap()->getAllCellsOfType(TERRAIN_SAND);
            if (sandCells.empty()) {
                return -1;
            }
            return sandCells[RNG::rnd(static_cast<int>(sandCells.size()))];
        }
        return value;
    };

    for (int bloom : selectedMap->blooms) {
        int bloomCell = resolveCell(bloom);
        if (bloomCell < 0) continue;
        mapEditor.createCell(bloomCell, TERRAIN_BLOOM, 0);
    }

    for (int field : selectedMap->fields) {
        int fieldCell = resolveCell(field);
        if (fieldCell < 0) continue;
        mapEditor.createRandomField(fieldCell, TERRAIN_SPICE, 25 + (RNG::rnd(50)));
    }
    if (!selectedMap->fields.empty()) {
        mapEditor.smoothMap();
    }

    if (m_settings->isDebugMode()) {
        Logger::info(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "Starting positions before shuffling:");
        for (int i = 0; i < startCellsOnSkirmishMap; i++) {
            Logger::info(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "iStartPositions[{}] = [{}]", i, iStartPositions[i]);
        }
    }

    if (!m_settings->isAutoTest()) { // an auto-test keeps every player on the same start position
        Logger::info(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "Shuffling starting positions");
        std::shuffle(iStartPositions.begin(), iStartPositions.end(), RNG::getGenerator());
    }

    if (m_settings->isDebugMode()) {
        Logger::info(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "Starting positions after shuffling:");
        for (int i = 0; i < startCellsOnSkirmishMap; i++) {
            Logger::info(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "iStartPositions[{}] = [{}]", i, iStartPositions[i]);
        }
    }

    int maxThinkingAIs = MAX_PLAYERS;
    if (m_settings->isOneAi()) {
        maxThinkingAIs = 1;
    }

    if (m_settings->isDisableAI()) {
        maxThinkingAIs = 0;
    }

    // set up players
    for (int p = 0; p < MAX_PLAYERS; p++) {
        s_SkirmishPlayer &sSkirmishPlayer = skirmishPlayer[p];

        houseID iHouse = sSkirmishPlayer.iHouse; // get house selected, which can be 0 for RANDOM

        // not playing.. do nothing (only for playable factions)
        bool playableFaction = p < AI_CPU5;

        if (playableFaction) {
            if (!sSkirmishPlayer.bPlaying) {
                // make sure it is a brain dead AI...
                cPlayer* cPlayer = m_objects->getPlayer(p);
                cPlayer->init(p, nullptr);
                continue;
            }

            // house = 0 means pick random house
            if (iHouse == houseID::GENERALHOUSE) {
                std::vector<houseID> available = {houseID::HARKONNEN, houseID::ATREIDES, houseID::ORDOS, houseID::SARDAUKAR};
                for (int pl = 0; pl < AI_WORM; pl++) {
                    houseID usedHouse = (skirmishPlayer[pl].iHouse != houseID::GENERALHOUSE)
                        ? skirmishPlayer[pl].iHouse
                        : m_objects->getPlayer(pl)->getHouse();
                    available.erase(
                        std::remove(available.begin(), available.end(), usedHouse),
                        available.end());
                }
                if (available.empty()) {
                    Logger::warn(COMP_SKIRMISHSETUP, "cSetupSkirmishState",
                        "Player [{}] wanted a random house but all houses are taken — assigning duplicate. House setup: [0]={} [1]={} [2]={} [3]={} [4]={}",
                        p,
                        skirmishPlayer[0].iHouse, skirmishPlayer[1].iHouse,
                        skirmishPlayer[2].iHouse, skirmishPlayer[3].iHouse,
                        skirmishPlayer[4].iHouse);
                    available = {houseID::HARKONNEN, houseID::ATREIDES, houseID::ORDOS, houseID::SARDAUKAR};
                }
                iHouse = available[RNG::rnd(available.size())];
            }
        }
        else {
            if (p == AI_CPU5) {
                iHouse = houseID::FREMEN;
            }
            else {
                iHouse = houseID::GENERALHOUSE;
            }
        }

        cPlayer* pPlayer = m_objects->getPlayer(p);

        // TEAM Logic
        if (p == HUMAN) {
            pPlayer->init(p, nullptr);
        }
        else if (p == AI_CPU5) {
            auto brain = std::make_unique<brains::cPlayerBrainFremenSuperWeapon>(pPlayer);
            brain->serviceInit(m_services);
            pPlayer->init(p, std::move(brain));
        }
        else if (p == AI_CPU6) {
            auto brain = std::make_unique<brains::cPlayerBrainSandworm>(pPlayer);
            brain->serviceInit(m_services);
            pPlayer->init(p, std::move(brain));
        }
        else {
            if (maxThinkingAIs > 0) {
                auto brain = brains::createSkirmishBrain(pPlayer, m_settings->isSkirmishRules());
                brain->serviceInit(m_services);
                pPlayer->init(p, std::move(brain));
                maxThinkingAIs--;
            }
            else {
                pPlayer->init(p, nullptr);
            }
        }

        pPlayer->setCredits((p == HUMAN && m_spectator) ? 0 : sSkirmishPlayer.iCredits);
        pPlayer->setHouse(iHouse);

        // from here, ignore non playable factions
        if (!playableFaction) continue;

        // the auto-test has 3 computer players on a map with 3 start positions: the watcher takes none
        const int startIndex = (m_settings->isAutoTest() && p != HUMAN) ? p - 1 : p;
        pPlayer->setFocusCell(iStartPositions[startIndex]);

        // Set map position
        if (p == HUMAN) {
            m_mapCamera->centerAndJumpViewPortToCell(pPlayer->getFocusCell());
        }

        // a watcher has no base, and sees the whole map
        if (p == HUMAN && m_spectator) {
            for (int cell = 0; cell < m_objects->getMap()->getMaxCells(); cell++) {
                m_objects->getMap()->setVisibleFor(cell, HUMAN);
            }
            continue;
        }

        // create constyard
        const s_PlaceResult &result = pPlayer->canPlaceStructureAt(pPlayer->getFocusCell(), structureID::CONSTYARD);
        if (!result.success) {
            // when failure, create mcv instead
            cUnits::unitCreate(m_objects, m_services->info, m_eventEmitter, pPlayer->getFocusCell(), unitTypeID::MCV, p, true);
        }
        else {
            pPlayer->placeStructure(pPlayer->getFocusCell(), structureID::CONSTYARD, 100);
        }
    }


    // amount of units
    int u = 0;
    int maxAmountOfStartingUnits = 0;

    for (int p = 0; p < MAX_PLAYERS; p++) {
        s_SkirmishPlayer &sSkirmishPlayer = skirmishPlayer[p];
        if (sSkirmishPlayer.startingUnits > maxAmountOfStartingUnits) {
            maxAmountOfStartingUnits = sSkirmishPlayer.startingUnits;
        }
    }

    // create units
    // restrict the random starting-unit pool to the selected tech level, so we
    // never spawn units the player could not have built at that tech level
    // (e.g. Devastators at tech level 3). See issue #1281.
    std::vector<unitTypeID> eligibleUnitTypes = getEligibleStartingUnitTypes(techLevel);

    while (u < maxAmountOfStartingUnits) {
        // pick a random unit type from the tech-level-eligible pool
        unitTypeID iType = eligibleUnitTypes[RNG::rnd(eligibleUnitTypes.size())];

        for (int p = 0; p < MAX_PLAYERS; p++) {
            cPlayer* pPlayer = m_objects->getPlayer(p);
            s_SkirmishPlayer &pSkirmishPlayer = skirmishPlayer[p];

            if (!pSkirmishPlayer.bPlaying || (p == HUMAN && m_spectator)) continue; // skip non playing players and a watcher

            if (u >= pSkirmishPlayer.startingUnits) {
                continue; // skip this player
            }

            unitTypeID iPlayerUnitType = pPlayer->getSameOrSimilarUnitType(iType);

            int minRange = 3;
            int maxRange = 12;
            int cell = m_objects->getMap()->getRandomCellFromWithRandomDistanceValidForUnitType(pPlayer->getFocusCell(),
                       minRange,
                       maxRange,
                       iPlayerUnitType);

            cUnits::unitCreate(m_objects, m_services->info, m_eventEmitter, cell, iPlayerUnitType, p, true);

            Logger::trace(COMP_SKIRMISHSETUP, "Creating units",
                    "{} wants {} amount of units; amount created {}", 
                    pPlayer->getHouse(), pSkirmishPlayer.startingUnits, u);
        }

        u++;
    }

    // TEAM LOGIC here, so we can decide which is Atreides and thus should be allied with Fremen...
    for (int p = 0; p < MAX_PLAYERS; p++) {
        cPlayer* player = m_objects->getPlayer(p);
        s_SkirmishPlayer &sSkirmishPlayer = skirmishPlayer[p];
        if (p == HUMAN) {
            player->setTeam(sSkirmishPlayer.team);
        }
        else if (p == AI_CPU5) {   // AI for fremen (super weapon)
            player->setTeam(AI_CPU5);
        }
        else if (p == AI_CPU6) {
            player->setTeam(AI_CPU6); // worm team is against everyone
        }
        else {
            // all other AI's are their own team (campaign == AI's are friends, here they are enemies)
            player->setTeam(sSkirmishPlayer.team);
        }
    }

    for (int p = 0; p < MAX_PLAYERS; p++) {
        cPlayer* player = m_objects->getPlayer(p);
        if (player->getHouse() == houseID::ATREIDES) {
            m_objects->getPlayer(AI_CPU5)->setTeam(player->getTeam());
        }
    }


    // default flags (destroy everyone but me/my team)
    m_gameConditionChecker->setWinFlags(m_spectator ? 0 : 3);
    m_gameConditionChecker->setLoseFlags(m_spectator ? 0 : 1);
    if (m_spectator) {
        m_objects->getPlayer(HUMAN)->evaluateStillAlive(); // owns nothing: no "you have been defeated" later
    }

    m_audioContext->playMusicByType(eMusicType::PEACE, false, false, m_objects->getPlayer(HUMAN)->getHouse());

    m_objects->getMap()->setAutoSpawnSpiceBlooms(spawnBlooms);
    m_objects->getMap()->setAutoDetonateSpiceBlooms(detonateBlooms);
    m_objects->getMap()->setDesiredAmountOfWorms(spawnWorms);

    // spawn requested amount of worms at start
    if (spawnWorms > 0) {
        int worms = spawnWorms;
        int minDistance = worms * 12; // so on 64x64 maps this still could work
        int maxDistance = worms * 32; // 128 / 4
        int wormCell = m_objects->getMapGeometry()->getRandomCell();
        int failures = 0;
        Logger::info(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "Skirmish game with {} sandworms, minDistance {}, maxDistance {}", worms, minDistance, maxDistance);
        while (worms > 0) {
            int cell = m_objects->getMap()->getRandomCellFromWithRandomDistanceValidForUnitType(wormCell, minDistance, maxDistance,
                       unitTypeID::SANDWORM);
            if (cell < 0) {
                // retry
                failures++;
                if (failures > 10) {
                    // too many failed attempts, just stop
                    Logger::warn(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "Failed too many times to find spot for sandworm, aborting!");
                    break;
                }
                continue;
            }
            Logger::info(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "Spawning sandworm at {}", cell);
            cUnits::unitCreate(m_objects, m_services->info, m_eventEmitter, cell, unitTypeID::SANDWORM, AI_WORM, true);
            wormCell = cell; // start from here to spawn new worm
            worms--;
            failures = 0; // reset failures
        }
    }
    else {
        Logger::info(COMP_SKIRMISHSETUP, "cSetupSkirmishState", "Skirmish game without sandworms");
    }

    perf::PerfLog::instance().stop(); // a new game gets a new file

    auto drawManager = m_services->drawManager;
    drawManager->missionInit();
    m_stateTransitions->setNextStateWithFade(eGameState::PLAYING);
}

eGameStateType cSetupSkirmishState::getType()
{
    return GAMESTATE_SETUP_SKIRMISH;
}

void cSetupSkirmishState::onNotifyMouseEvent(const s_MouseEvent &event)
{
    switch (event.eventType) {
        case MOUSE_LEFT_BUTTON_CLICKED:
            onMouseLeftButtonClicked(event);
            break;
        case MOUSE_RIGHT_BUTTON_CLICKED:
            onMouseRightButtonClicked(event);
            break;
        case MOUSE_MOVED_TO:
            onMouseMovedTo(event);
            break;
        default:
            break;
    }

    backButton->onNotifyMouseEvent(event);
    startButton->onNotifyMouseEvent(event);
    modifyButton->onNotifyMouseEvent(event);
    newMapButton->onNotifyMouseEvent(event);
    surpriseMeButton->onNotifyMouseEvent(event);
    nextMapButton->onNotifyMouseEvent(event);
    previousMapButton->onNotifyMouseEvent(event);
}

void cSetupSkirmishState::onMouseRightButtonClicked(const s_MouseEvent &)
{
    onMouseRightButtonClickedAtStartPoints();
    onMouseRightButtonClickedAtWorms();
    onMouseRightButtonClickedAtPlayerList();
    onMouseRightButtonClickedAtTechLevel();
}

void cSetupSkirmishState::onMouseRightButtonClickedAtPlayerList()  // draw players who will be playing ;)
{
    for (int p = 0; p < (AI_WORM - 1); p++) {
        const int iDrawY = playerList.getY() + 4 + (p * 22);

        if (p < iStartingPoints) {
            s_SkirmishPlayer &sSkirmishPlayer = skirmishPlayer[p];
            if (!sSkirmishPlayer.bPlaying) continue;

            // HOUSE
            const int houseX = 74;
            const int houseY = iDrawY;
            cRectangle houseRec = cRectangle(houseX, houseY, 76, 16);
            // on click:
            if (houseRec.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
                const int previousHouse = std::to_underlying(sSkirmishPlayer.iHouse) - 1;
                sSkirmishPlayer.iHouse = previousHouse < 0 ? houseID::SARDAUKAR : toHouseID(previousHouse);
            }

            // Credits
            const int creditsX = 174;
            const int creditsY = iDrawY;
            cRectangle creditsRect = cRectangle(creditsX, creditsY, 56, 16);

            // on click:
            if (creditsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
                sSkirmishPlayer.iCredits -= 500;
                if (sSkirmishPlayer.iCredits < 1000) {
                    sSkirmishPlayer.iCredits = 10000;
                }
            }

            // Units
            const int startingUnitsX = 272;
            const int startingUnitsY = iDrawY;
            cRectangle startingUnitsRect = cRectangle(startingUnitsX, startingUnitsY, 21, 16);
            // on click:
            if (startingUnitsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
                sSkirmishPlayer.startingUnits--;
                if (sSkirmishPlayer.startingUnits < 0) {
                    sSkirmishPlayer.startingUnits = 10;
                }
            }

            // Credits
            const int teamsX = 340;
            const int teamsY = iDrawY;
            cRectangle teamsRect = cRectangle(teamsX, teamsY, 21, 16);
            // on click:
            if (teamsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
                sSkirmishPlayer.team--;
                if (sSkirmishPlayer.team < 1) {
                    sSkirmishPlayer.team = iStartingPoints;
                }
            }
        }
    }
}

void cSetupSkirmishState::onMouseLeftButtonClicked(const s_MouseEvent &)
{
    onMouseLeftButtonClickedAtMapList(selectArea);
    onMouseLeftButtonClickedAtStartPoints();
    onMouseLeftButtonClickedAtWorms();
    onMouseLeftButtonClickedAtSpawnBlooms();
    onMouseLeftButtonClickedAtDetonateBlooms();
    onMouseLeftButtonClickedAtPlayerList();
    onMouseLeftButtonClickedAtTechLevel();
}

void cSetupSkirmishState::onMouseLeftButtonClickedAtPlayerList()
{
    for (int p = 0; p < (AI_WORM - 1); p++) {
        int iDrawY = playerList.getY() + 4 + (p * 22);
        int iDrawX = 4;

        if (p < iStartingPoints) {
            s_SkirmishPlayer &sSkirmishPlayer = skirmishPlayer[p];
            // player playing or not

            cRectangle brainRect = cRectangle(iDrawX, iDrawY, 73, 16);
            // on click:
            // only allow changing 'playing' state of CPU 2 or 3 (not 1, as there should always be one playing CPU)
            if (brainRect.isPointWithin(m_mouse->getX(),m_mouse->getY())) {
                if (p == HUMAN) {
                    m_spectator = !m_spectator;
                }
                else if (p > 1) {
                    if (sSkirmishPlayer.bPlaying) {
                        sSkirmishPlayer.bPlaying = false;
                    }
                    else {
                        sSkirmishPlayer.bPlaying = true;
                    }
                }
            }

            if (!sSkirmishPlayer.bPlaying) {
                continue;
            }

            // HOUSE
            int houseX = 74;
            int houseY = iDrawY;
            cRectangle houseRec = cRectangle(houseX, houseY, 76, 16);
            // on click:
            if (houseRec.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
                const houseID nextHouse = toHouseID(std::to_underlying(sSkirmishPlayer.iHouse) + 1);
                sSkirmishPlayer.iHouse = nextHouse > houseID::SARDAUKAR ? houseID::GENERALHOUSE : nextHouse;
            }

            // Credits
            int creditsX = 174;
            int creditsY = iDrawY;
            cRectangle creditsRect = cRectangle(creditsX, creditsY, 56, 16);
            // on click:
            if (creditsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
                sSkirmishPlayer.iCredits += 500;
                if (sSkirmishPlayer.iCredits > 10000) {
                    sSkirmishPlayer.iCredits = 1000;
                }
            }

            // Units
            int startingUnitsX = 272;
            int startingUnitsY = iDrawY;
            cRectangle startingUnitsRect = cRectangle(startingUnitsX, startingUnitsY, 21, 16);
            // on click:
            if (startingUnitsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
                sSkirmishPlayer.startingUnits++;
                if (sSkirmishPlayer.startingUnits > 10) {
                    sSkirmishPlayer.startingUnits = 0;
                }
            }

            // Credits
            int teamsX = 340;
            int teamsY = iDrawY;
            cRectangle teamsRect = cRectangle(teamsX, teamsY, 21, 16);
            //  on click:
            if (teamsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
                sSkirmishPlayer.team++;
                if (sSkirmishPlayer.team > iStartingPoints) {
                    sSkirmishPlayer.team = 1;
                }
            }
        }
    }
}

void cSetupSkirmishState::onMouseLeftButtonClickedAtDetonateBlooms()
{
    if (spawnBlooms) {
        if (detonateBloomsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
            detonateBlooms = !detonateBlooms;
        }
    }
}

void cSetupSkirmishState::onMouseLeftButtonClickedAtSpawnBlooms()
{
    if (bloomsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
        spawnBlooms = !spawnBlooms;
    }
}

void cSetupSkirmishState::onMouseLeftButtonClickedAtWorms()
{
    if (wormsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
        spawnWorms += 1;
        if (spawnWorms > 4) {
            spawnWorms = 0;
        }
    }
}

void cSetupSkirmishState::onMouseLeftButtonClickedAtStartPoints()
{
    if (iSkirmishMap == 0) { // random map selected
        if (startPointsRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
            iStartingPoints++;

            if (iStartingPoints > 4) {
                iStartingPoints = 2;
            }

            generateRandomMap();
        }
    }
}

void cSetupSkirmishState::onMouseLeftButtonClickedAtMapList(const cRectangle &selectMapRect)
{
    int const margin = 5;
    int iDrawX = selectMapRect.getX() + margin;
    int iDrawY = selectMapRect.getY() + margin;

    int endIndex = mapStartingIndexToDisplay + maxMapsInSelectArea;

    // for every map that we read , draw here
    for (int j = mapStartingIndexToDisplay; j < endIndex; j++) {
        int mapIndexToConsiderClickedAt = j;

        if (m_previewMaps->getMapCount() < mapIndexToConsiderClickedAt) {
            continue;
        }

        // no title, safety measure
        s_PreviewMap *mapToConsiderClickedAt = m_previewMaps->getMap(mapIndexToConsiderClickedAt);
        if (mapToConsiderClickedAt->name.empty()) {
            continue;
        }

        cRectangle rect = cRectangle(iDrawX, iDrawY, mapItemButtonWidth, mapItemButtonHeight);
        const bool mouseHoversOverMapTile = rect.isPointWithin(m_mouse->getMouseCoords());

        if (mapToConsiderClickedAt->validMap && mouseHoversOverMapTile) {
            // Mark map as selected
            iSkirmishMap = mapIndexToConsiderClickedAt;

            // If Random map pressed, generate it
            if (mapIndexToConsiderClickedAt == 0) {
                generateRandomMap();
            } else {
                // Else, count the starting points from selected map, and set it
                iStartingPoints = 0;
                for (int s : mapToConsiderClickedAt->iStartCell) {
                    if (s > -1) {
                        iStartingPoints++;
                    }
                }
                // remove CPU players if new map has less starting points than currently set
                for (int p = iStartingPoints; p < (AI_WORM - 1); p++) {
                    skirmishPlayer[p].bPlaying = false;
                }
            }
        }

        // Determine next tile coordinates, and if needed wrap to next row
        iDrawX += mapItemButtonWidth + 15;

        if ((iDrawX + mapItemButtonWidth) > selectArea.getEndX()) {
            iDrawX = selectMapRect.getX() + margin;
            iDrawY += mapItemButtonHeight + 15;
        }
    }
}

bool cSetupSkirmishState::startAutoTestGame()
{
    // the same configuration for every game, so the games (and the two skirmish brains) can be compared
    static constexpr const char *MAP_TITLE = "Focal Point";
    static constexpr std::array HOUSES = {houseID::ATREIDES, houseID::HARKONNEN, houseID::ORDOS};

    iSkirmishMap = -1;
    for (int i = 1; i <= m_previewMaps->getMapCount(); i++) {
        const s_PreviewMap *map = m_previewMaps->getMap(i);
        if (map->validMap && map->name == MAP_TITLE) {
            iSkirmishMap = i;
        }
    }
    if (iSkirmishMap < 0) return false;

    iStartingPoints = 3;
    m_spectator = true;
    for (int p = 1; p < AI_CPU5; p++) {
        s_SkirmishPlayer &player = skirmishPlayer[p];
        player.bPlaying = p <= static_cast<int>(HOUSES.size());
        if (!player.bPlaying) continue;
        player.iHouse = HOUSES[p - 1];
        player.iCredits = 5000;
        player.startingUnits = 3;
        player.team = p + 1;
    }
    spawnWorms = 2;
    spawnBlooms = true;
    detonateBlooms = true;
    techLevel = 9;

    prepareSkirmishGameToPlayAndTransitionToCombatState(iSkirmishMap);
    return true;
}

void cSetupSkirmishState::surpriseMe()
{
    // Collect valid map indices
    int mapCount = m_previewMaps->getMapCount();
    std::vector<int> validIndices;
    for (int i = 0; i < mapCount; i++) {
        if (m_previewMaps->isValidMap(i)) {
            validIndices.push_back(i);
        }
    }
    if (validIndices.empty()) {
        return;
    }

    iSkirmishMap = validIndices[RNG::rnd(validIndices.size())];

    if (iSkirmishMap == 0) {
        iStartingPoints = 2 + RNG::rnd(3); // 2 to 4
        generateRandomMap();
    }
    else {
        auto *selectedMap = m_previewMaps->getMap(iSkirmishMap);
        int maxPlayers = 0;
        for (int s : selectedMap->iStartCell) {
            if (s > -1) {
                maxPlayers++;
            }
        }
        iStartingPoints = 2 + RNG::rnd(maxPlayers - 1); // 2 to maxPlayers
    }

    for (int p = 0; p < (AI_WORM - 1); p++) {
        s_SkirmishPlayer &player = skirmishPlayer[p];
        player.bPlaying = (p < iStartingPoints);
        player.iHouse = houseID::GENERALHOUSE;
        player.iCredits = 1000 + RNG::rnd(19) * 500;
    }
    skirmishPlayer[HUMAN].bPlaying = true;

    prepareSkirmishGameToPlayAndTransitionToCombatState(iSkirmishMap);
}

void cSetupSkirmishState::generateRandomMap()
{
    PreviewMapView *randomView = m_previewMaps->getView(0);
    s_PreviewMap *randomMap = &randomView->map;
    int randomMapWidth = 128;
    int randomMapHeight = 128;

    if (randomView->terrain == nullptr) {
        randomView->terrain = SDL_CreateSurface(randomMapWidth, randomMapHeight, SDL_PIXELFORMAT_RGBA32);
    }

    // delete any preview texture if it exists
    delete randomView->previewTex;

    randomMapGenerator->generateRandomMap(randomMapWidth, randomMapHeight, iStartingPoints, *randomMap, m_objects);
    m_previewMaps->drawPreview(*randomMap, randomView->terrain);

    spawnWorms = (randomMapWidth * randomMapHeight > 64 * 64) ? 4 : 2;

    randomMap->validMap = true;
    randomMap->author = "D2TM";

    SDL_Texture* out = SDL_CreateTextureFromSurface(m_sdlDrawer->getRenderer(), randomView->terrain);
    if (out == nullptr) {
        Logger::error(COMP_SDL3, "cSetupSkirmishState", "Error creating texture from surface: {}", SDL_GetError());
        return;
    }
    SDL_SetTextureScaleMode(out, SDL_SCALEMODE_NEAREST);
    randomView->previewTex = new Texture(out, randomView->terrain->w, randomView->terrain->h);
}

void cSetupSkirmishState::drawMapList(const cRectangle &selectMapArea) const
{
    int const margin = 5;
    int iDrawX = selectMapArea.getX() + margin;
    int iDrawY = selectMapArea.getY() + margin;

    int endIndex = mapStartingIndexToDisplay + maxMapsInSelectArea;

    // for every map that we read , draw here
    for (int j = mapStartingIndexToDisplay; j < endIndex; j++) {
        int mapIndexToRender = j;

        if (m_previewMaps->getMapCount() < mapIndexToRender) {
            continue;
        }

        // no title, safety measure
        s_PreviewMap *mapToRender = m_previewMaps->getMap(mapIndexToRender);
        if (mapToRender->name.empty()) continue;

        // Start rendering
        bool isRenderingSelectedMap = mapIndexToRender == iSkirmishMap;

        // RENDERS ! & also get true/false if mouse hovers
        const bool bHover = guiDrawFrame(iDrawX, iDrawY, mapItemButtonWidth, mapItemButtonHeight);

        Color textColor = bHover ? Color::Red : Color::White;

        if (bHover && mapToRender->validMap && m_mouse->isLeftButtonClicked()) {
            // RENDERS (AGAIN)!
            guiDrawFramePressed(iDrawX, iDrawY, mapItemButtonWidth, mapItemButtonHeight);
        }

        // selected map, always render as pressed with a bright border
        if (isRenderingSelectedMap) {
            textColor = bHover ? colorDarkerYellow : Color::Yellow;
            // RENDERS (AGAIN)!
            guiDrawFramePressed(iDrawX, iDrawY, mapItemButtonWidth, mapItemButtonHeight);
            m_sdlDrawer->renderRectColor(iDrawX - 2, iDrawY - 2, mapItemButtonWidth + 4, mapItemButtonHeight + 4, Color::Yellow);
        }

        // In case invalid map, render as not-selectable
        if (!mapToRender->validMap) {
            textColor = colorDisabled;
        }

        const int availableTextWidth = mapItemButtonWidth - 8;
        const std::string *nameToRender = &mapToRender->name;
        std::string truncatedName;
        if (m_textDrawer->getTextLength(mapToRender->name) > availableTextWidth) {
            truncatedName = mapToRender->name;
            while (!truncatedName.empty() && m_textDrawer->getTextLength(truncatedName + "...") > availableTextWidth) {
                truncatedName.pop_back();
            }
            truncatedName += "...";
            nameToRender = &truncatedName;
        }
        m_textDrawer->drawText(iDrawX + 4, iDrawY + 4, textColor, *nameToRender);

        Texture *tex = nullptr;
        if (mapIndexToRender == 0) {
            // random map, render the 'random map' texture
            tex = m_gfxinter->getTexture(m_texBmpUnknownmap);
        } else {
            tex = m_previewMaps->getView(mapIndexToRender)->previewTex;
        }

        // Render preview map on tile
        cRectangle dest = cRectangle(iDrawX + 4, iDrawY + 20, mapItemButtonWidth - 8, mapItemButtonHeight - 24);
        m_sdlDrawer->renderStrechFullSprite(tex, dest);

        // Determine next tile coordinates, and if needed wrap to next row
        iDrawX += mapItemButtonWidth + 15;

        if ((iDrawX + mapItemButtonWidth) > selectArea.getEndX()) {
            iDrawX = selectMapArea.getX() + margin;
            iDrawY += mapItemButtonHeight + 15;
        }
    }
}

void cSetupSkirmishState::onMouseRightButtonClickedAtStartPoints()
{
    if (iSkirmishMap == 0) { // random map selected
        if (startPointsRect.isPointWithin(m_mouse->getMouseCoords())) {
            iStartingPoints--;

            if (iStartingPoints < 2) { // < 2 startpoints is not allowed
                iStartingPoints = 4; // wrap around to max
            }

            generateRandomMap();
        }
    }
}

void cSetupSkirmishState::onMouseRightButtonClickedAtWorms()
{
    if (wormsRect.isPointWithin(m_mouse->getMouseCoords())) {
        spawnWorms -= 1;
        if (spawnWorms < 0) {
            spawnWorms = 4;
        }
    }
}


void cSetupSkirmishState::onMouseRightButtonClickedAtTechLevel()
{
    if (techLevelRect.isPointWithin(m_mouse->getMouseCoords())) {
        techLevel--;

        if (techLevel < 2) { // < 2 techlevel is not allowed
            techLevel = 10; // wrap around to max
        }
    }
}

void cSetupSkirmishState::onMouseLeftButtonClickedAtTechLevel()
{
    if (techLevelRect.isPointWithin(m_mouse->getX(), m_mouse->getY())) {
        techLevel++;
        if (techLevel > 10) {
            techLevel = 2;
        }
    }
}

void cSetupSkirmishState::onMouseMovedTo(const s_MouseEvent &)
{
}

void cSetupSkirmishState::moveCursor(int deltaX, int deltaY)
{
    int maxIndex = m_previewMaps->getMapCount();

    if (iSkirmishMap == -1) {
        iSkirmishMap = mapStartingIndexToDisplay;
    } else {
        int newIndex = iSkirmishMap + deltaX + deltaY * maxMapsInSelectAreaHorizontally;
        iSkirmishMap = std::clamp(newIndex, 0, maxIndex);
    }

    mapStartingIndexToDisplay = (iSkirmishMap / maxMapsInSelectArea) * maxMapsInSelectArea;

    if (iSkirmishMap == 0) return;

    s_PreviewMap* map = m_previewMaps->getMap(iSkirmishMap);
    if (!map->validMap) return;

    iStartingPoints = 0;
    for (int s : map->iStartCell) {
        if (s > -1) iStartingPoints++;
    }
    for (int p = iStartingPoints; p < (AI_WORM - 1); p++) {
        skirmishPlayer[p].bPlaying = false;
    }
}

void cSetupSkirmishState::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    if (event.isType(eKeyEventType::PRESSED)) {
        if (event.isAction(eKeyAction::MENU_BACK)) {
            m_stateTransitions->setNextStateWithFade(eGameState::MENU);
        }
        if (event.isAction(eKeyAction::SCROLL_LEFT)) {
            moveCursor(-1, 0);
        }
        if (event.isAction(eKeyAction::SCROLL_RIGHT)) {
            moveCursor(1, 0);
        }
        if (event.isAction(eKeyAction::SCROLL_UP)) {
            moveCursor(0, -1);
        }
        if (event.isAction(eKeyAction::SCROLL_DOWN)) {
            moveCursor(0, 1);
        }
        if (event.isAction(eKeyAction::MENU_CONFIRM)) {
            if (m_previewMaps->isValidMap(iSkirmishMap)) {
                prepareSkirmishGameToPlayAndTransitionToCombatState(iSkirmishMap);
            }
        }
    }
}

