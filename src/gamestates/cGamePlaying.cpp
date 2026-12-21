/**
 * @file cGamePlaying.cpp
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
#include "gamestates/cGamePlaying.h"
#include "gameobjects/players/HouseID.hpp"
#include "include/definitions.h"
#include "gameobjects/structures/StructureID.hpp"
#include "building/cItemBuilder.h"
#include "gameobjects/structures/cStructureFactory.h"
#include "gameobjects/particles/cParticles.h"
#include "gameobjects/structures/cStructures.h"
#include "gameobjects/particles/cParticle.h"
#include "gameobjects/projectiles/bullet.h"
#include "gameobjects/projectiles/cBullets.h"
#include "drawers/SDLDrawer.hpp"
#include "utils/Graphics.hpp"
#include "context/GameContext.hpp"
#include "context/AudioContext.hpp"
#include "gameobjects/units/cReinforcements.h"
#include "gameobjects/units/cUnits.h"
#include <SDL3/SDL.h>
#include "managers/cDrawManager.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "controls/cGameControlsContext.h"
#include "context/cGameObjectContext.h"
#include "context/cInfoContext.h"
#include "game/GameStateTransition.hpp"
#include "game/ScenarioFlow.hpp"
#include "game/MissionFlow.hpp"
#include "game/cTimeManager.h"
#include "game/cScreenFader.h"
#include "game/cScreenShake.h"
#include "game/cEventEmitter.h"
#include "controls/cMouse.h"
#include "controls/eKeyAction.h"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/map/MapGeometry.hpp"
#include "gameobjects/map/cMap.h"
#include "gameobjects/structures/cStructureInfo.h"
#include "drawers/cTextDrawer.h"
#include "sidebar/cBuildingListItem.h"
#include "utils/cExpandingRectangle.h"
#include "utils/Log.h"
#include "utils/cStructureUtils.h"
#include "utils/RNG.hpp"
#include "utils/common.h"

#include <algorithm>
#include "include/cAssert.h"
#include <cmath>
#include <format>
#include "sidebar/cSideBar.h"
#include "context/TextContext.hpp"
#include "drawers/cMiniMapDrawer.h"
#include "drawers/cOrderDrawer.h"
#include "game/cGameSettings.h"
#include "gamestates/cGameState.h"
#include "include/sGameEvent.h"
#include "include/sGameServices.h"
#include "gameobjects/cSpecialInfos.h"
#include "include/eGameState.h"
#include "gameobjects/units/UnitTypeID.hpp"

cGamePlaying::cGamePlaying(sGameServices* services) :
    cGameState(services),
    m_objects(services->objects),
    m_info(services->info),
    m_settings(services->settings),
    m_structureUtils(services->structureUtils)
{
    d2tm_assert(m_objects != nullptr);
    d2tm_assert(m_info != nullptr);
    d2tm_assert(m_settings != nullptr);
    d2tm_assert(m_structureUtils != nullptr);
    m_TIMER_evaluatePlayerStatus = 5;

    //fix others pointers
    m_scenarioFlow = services->scenarioFlow;
    d2tm_assert(m_scenarioFlow != nullptr);
    m_missionFlow = services->missionFlow;
    d2tm_assert(m_missionFlow != nullptr);
    m_stateTransitions = services->stateTransitions;
    d2tm_assert(m_stateTransitions != nullptr);
    m_audioContext = m_ctx->getAudioContext();
    d2tm_assert(m_audioContext != nullptr);
    m_placeSound = m_audioContext->indexOf("SOUND_PLACE");
    m_screenFader = services->screenFader;
    d2tm_assert(m_screenFader != nullptr);
    m_mapCamera = services->mapCamera;
    d2tm_assert(m_mapCamera != nullptr);
    m_mapViewport = services->mapViewport;
    d2tm_assert(m_mapViewport != nullptr);
    m_mouse = services->mouse;
    d2tm_assert(m_mouse != nullptr);
    m_eventEmitter = services->eventEmitter;
    d2tm_assert(m_eventEmitter != nullptr);
    m_screenShake = services->screenShake;
    d2tm_assert(m_screenShake != nullptr);
    m_reinforcements = services->reinforcements;
    d2tm_assert(m_reinforcements != nullptr);
    m_structureFactory = services->objects->getStructureFactory();
    d2tm_assert(m_structureFactory != nullptr);
    m_drawManager = services->drawManager;
    d2tm_assert(m_drawManager != nullptr);
    m_textDrawer = m_ctx->getTextContext()->getBeneTextDrawer();
    m_timeManager = m_ctx->getTimeManager();
    d2tm_assert(m_textDrawer != nullptr);
    d2tm_assert(m_timeManager != nullptr);

    m_controlledPlayer = m_objects->getPlayer(HUMAN);
    m_drawManager->setPlayerToDraw(m_controlledPlayer);
    m_scenarioFlow->setPlayerToInteractFor(m_controlledPlayer);
}

cGamePlaying::~cGamePlaying()
{
}

void cGamePlaying::centerCameraOnUnits(const std::vector<int>& unitIds)
{
    int sumX = 0, sumY = 0, count = 0;
    int mapWidth = m_objects->getMapGeometry()->getWidth();
    for (int id : unitIds) {
        cUnit* u = m_objects->getUnit(id);
        if (!u->isValid()) continue;
        sumX += u->getCellX();
        sumY += u->getCellY();
        count++;
    }
    if (count == 0) return;
    int centroidCell = (sumY / count) * mapWidth + (sumX / count);
    m_mapCamera->centerAndJumpViewPortToCell(centroidCell);
}

void cGamePlaying::thinkFast()
{
    const perf::PerfScope perfScope(perf::Part::ThinkFast);
    m_drawManager->thinkFast_statePlaying();

    m_mapCamera->thinkFast();

    for (cPlayer* pPlayer : m_objects->getPlayers()) {
        pPlayer->thinkFast();
    }

    // structures think
    std::optional<perf::PerfScope> partScope;
    partScope.emplace(perf::Part::StructureThink);
    for (const auto &slot : m_objects->getStructures()) {
        cAbstractStructure *pStructure = slot.get();
        if (pStructure == nullptr) continue;
        if (pStructure->isValid()) {
            pStructure->thinkFast();       // think about actions going on
            pStructure->think_animation(); // think about animating
            pStructure->think_guard();     // think about 'guarding' the area (turrets only)
        }

        if (pStructure->isDead()) {
            m_structureFactory->deleteStructureInstance(pStructure);
        }
    }

    partScope.reset();

    // structures that died since the last tick are no longer referenced
    m_objects->getStructures().destroyDetached();

    for (cPlayer* pPlayer : m_objects->getPlayers()) {
        cItemBuilder *itemBuilder = pPlayer->getItemBuilder();
        if (itemBuilder) {
            itemBuilder->thinkFast();
        }
    }

    m_objects->getMap()->thinkFast();

    m_screenShake->reduce();

    // units think (move only)
    partScope.emplace(perf::Part::UnitThink);
    for (cUnit &cUnit : *m_objects->getUnits()) {
        if (!cUnit.isValid()) continue;
        cUnit.thinkFast();
    }
    partScope.reset();

    for (cParticle &pParticle : m_objects->getParticles()) {
        if (!pParticle.isValid()) continue;
        pParticle.thinkFast();
    }

    // when not drawing the options, the game does all it needs to do
    // bullets think
    for (cBullet &cBullet : m_objects->getBullets()) {
        if (!cBullet.bAlive) continue;
        cBullet.thinkFast();
    }

    if (!m_trackedUnitIds.empty()) {
        std::erase_if(m_trackedUnitIds, [&](int id) {
            return !m_objects->getUnit(id)->isValid();
        });
        if (!m_trackedUnitIds.empty()) {
            float sumX = 0, sumY = 0;
            cExpandingRectangle bounds;
            for (int id : m_trackedUnitIds) {
                cUnit* u = m_objects->getUnit(id);
                float px = u->getPosX(), py = u->getPosY();
                sumX += px; sumY += py;
                bounds.expand(px, py);
            }
            bounds.expandBy(3 * TILESIZE_WIDTH_PIXELS);
            m_mapCamera->zoomOutToFit(bounds);

            int count = static_cast<int>(m_trackedUnitIds.size());
            m_mapCamera->trackToAbsPosition(sumX / count, sumY / count);
        }
    }
}

void cGamePlaying::thinkNormal()
{
        logPerformance();
        const perf::PerfScope perfScope(perf::Part::ThinkNormal);

        // units think
        std::optional<perf::PerfScope> unitScope;
        unitScope.emplace(perf::Part::UnitThink);
        for (int i = 0; i < m_objects->getUnitsSize(); i++) {
            cUnit *cUnit = m_objects->getUnit(i);
            if (cUnit->isValid()) {
                cUnit->think();
            }
        }

        unitScope.reset();

        m_objects->getMap()->thinkNormal();

        m_drawManager->think();

        //@mira move to Players
        for (int i = 0; i < MAX_PLAYERS; i++) {
            m_objects->getPlayer(i)->think();
        }
}

void cGamePlaying::logPerformance() const
{
    if (!m_settings->isSkirmish()) return;

    perf::PerfLog &log = perf::PerfLog::instance();
    if (!log.isActive()) {
        log.start(m_settings->isSkirmishRules());
    }
    if (!log.isIntervalOver()) return;

    perf::Context game;
    std::array<perf::Context, perf::PLAYERS> players{};
    for (int i = 0; i < m_objects->getUnitsSize(); i++) {
        cUnit *unit = m_objects->getUnit(i);
        if (!unit->isValid()) continue;
        game.units++;
        players[unit->getPlayer()->getId()].units++;
    }
    for (const auto &slot : m_objects->getStructures()) {
        cAbstractStructure *structure = slot.get();
        if (structure == nullptr || !structure->isValid()) continue;
        game.structures++;
        players[structure->getPlayer()->getId()].structures++;
    }
    log.write(game, players);
}

void cGamePlaying::thinkSlow()
{
    const perf::PerfScope perfScope(perf::Part::ThinkSlow);
    evaluatePlayerStatus(); // so we can call non-const from a const :S

    m_objects->getMap()->thinkSlow();

    if (!m_settings->isDisableReinforcements()) {
        m_reinforcements->thinkSlow();
    }

    // starports think per second for deployment (if any)
    std::optional<perf::PerfScope> structureScope;
    structureScope.emplace(perf::Part::StructureThink);
    for (int i = 0; i < MAX_STRUCTURES; i++) {
        cAbstractStructure *pStructure = m_objects->getStructures()[i];
        if (pStructure && pStructure->isValid()) {
            pStructure->thinkSlow();
        }
    }

    structureScope.reset();

    //@mira move to players
    for (int i = 0; i < MAX_PLAYERS; i++) {
        cPlayer* player = m_objects->getPlayer(i);
        player->thinkSlow();
    }
}


void cGamePlaying::drawTrackingOverlays() const
{
    if (m_trackedUnitIds.empty()) return;

    float pulse = 0.5f + 0.5f * std::sin(SDL_GetTicks() * 0.004f);
    Uint8 alpha = static_cast<Uint8>(128 + 127 * pulse);
    Color fadingYellow = Color::Yellow.withAlpha(alpha);

    int count = static_cast<int>(m_trackedUnitIds.size());
    std::string label = count == 1 ? "Tracking 1 unit" : std::format("Tracking {} units", count);

    const cRectangle* battlefield = m_mapViewport;
    m_textDrawer->drawTextCentered(label, battlefield->getX(), battlefield->getWidth(), cSideBar::TopBarHeight + 10, fadingYellow);

    m_sdlDrawer->setClippingFor(battlefield->getX(), battlefield->getY(),
                                   battlefield->getX() + battlefield->getWidth(),
                                   battlefield->getY() + battlefield->getHeight());

    for (int id : m_trackedUnitIds) {
        cUnit* u = m_objects->getUnit(id);
        if (!u->isValid()) continue;
        cRectangle box(u->draw_x(), u->draw_y(),
                       static_cast<int>(m_mapCamera->factorZoomLevel(u->getBmpWidth())),
                       static_cast<int>(m_mapCamera->factorZoomLevel(u->getBmpHeight())));
        m_sdlDrawer->renderRectColor(box, Color::Yellow, alpha);
    }

    m_sdlDrawer->resetClippingFor();
}

void cGamePlaying::draw() const
{
    const perf::PerfScope perfScope(perf::Part::Draw);
    m_drawManager->drawCombatState();
    drawTrackingOverlays();
    if (m_settings->shouldDrawFps()) {
        drawTextFps();
    }

    drawCombatMouse();

    if (m_settings->shouldDrawTime()) {
        drawTextTime();
    }
    // MOUSE
    m_drawManager->drawCombatMouse();
}

void cGamePlaying::onNotifyMouseEvent(const s_MouseEvent &event)
{
    cGameControlsContext *pContext = m_controlledPlayer->getGameControlsContext();
    pContext->onNotifyMouseEvent(event); // must be first because other classes rely on this context

    m_controlledPlayer->getSideBar()->onNotifyMouseEvent(event);
    m_mapCamera->onNotifyMouseEvent(event);

    m_drawManager->getMiniMapDrawer()->onNotifyMouseEvent(event);
    m_drawManager->getOrderDrawer()->onNotify(event);

    cItemBuilder *pBuilder = m_controlledPlayer->getItemBuilder();
    if (pBuilder) {
        pBuilder->onNotifyMouseEvent(event);
    }

    if (event.eventType == eMouseEventType::MOUSE_RIGHT_BUTTON_PRESSED && m_mouse->isMapScrolling()) {
        m_trackedUnitIds.clear();
    }
}

eGameStateType cGamePlaying::getType()
{
    return GAMESTATE_PLAYING;
}

void cGamePlaying::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    cGameControlsContext *pContext = m_controlledPlayer->getGameControlsContext();
    pContext->onNotifyKeyboardEvent(event);

    m_mapCamera->onNotifyKeyboardEvent(event);
    cItemBuilder *pBuilder = m_controlledPlayer->getItemBuilder();
    if (pBuilder) {
        pBuilder->onNotifyKeyboardEvent(event);
    }

    Logger::info(COMP_GAME, "cGamePlaying", "{}", event.toString());

    m_drawManager->onNotifyKeyboardEvent(event);

    switch (event.getType()) {
        case eKeyEventType::HOLD:
            onKeyDownGamePlaying(event);
            break;
        case eKeyEventType::PRESSED:
            onKeyPressedGamePlaying(event);
            break;
        default:
            break;
    }
}

void cGamePlaying::onNotifyGameEvent(const s_GameEvent &event)
{
    switch (event.eventType) {
        case eGameEventType::GAME_EVENT_SPECIAL_LAUNCH:
            if (const auto *launchEvent = std::get_if<LaunchDeathHandEvent>(&event.data)) {
                onEventSpecialLaunch(*launchEvent);
            } else {
                Logger::warn(COMP_GAME, "onNotifyGameEvent", "GAME_EVENT_SPECIAL_LAUNCH did not carry a LaunchDeathHandEvent");
            }
            break;
        case eGameEventType::GAME_EVENT_DESTROYED:
            if (const auto *destroyEvent = std::get_if<CommonEvent>(&event.data)) {
                onEventEntityDestroyed(*destroyEvent);
            } else {
                Logger::warn(COMP_GAME, "onNotifyGameEvent", "GAME_EVENT_DESTROYED did not carry a CommonEvent");
            }
            break;
        case eGameEventType::GAME_EVENT_CREATE_UNIT:
            if (const auto *deployEvent = std::get_if<DeployUnitEvent>(&event.data)) {
                onEventCreateUnit(*deployEvent);
            } else {
                Logger::warn(COMP_GAME, "onNotifyGameEvent", "GAME_EVENT_CREATE_UNIT did not carry a DeployUnitEvent");
            }
            break;
        default:
            break;
    }
}


void cGamePlaying::onPlayerDefeated(cPlayer *player)
{
    const s_GameEvent event {
        .eventType = eGameEventType::GAME_EVENT_PLAYER_DEFEATED,
        .data = CommonEvent {
            .entityType = eBuildType::SPECIAL,
            .player = player
        }
    };
    m_eventEmitter->emit(event);

    // player is defeated, if it was the controlling player it is no longer valid to control it
    if (player == m_controlledPlayer) {
        m_controlledPlayer = m_objects->getPlayer(HUMAN);
        m_drawManager->setPlayerToDraw(m_controlledPlayer);
        m_scenarioFlow->setPlayerToInteractFor(m_controlledPlayer);
    }

    player->setHouse(houseID::GENERALHOUSE);

    for (int unitId : player->getAllMyUnits()) {
        cUnit *pUnit = m_objects->getUnit(unitId);
        if (!pUnit->isAirbornUnit()) continue;
        pUnit->retreatToMapEdge();
    }
}

void cGamePlaying::evaluatePlayerStatus()
{
    // checked before the defeat evaluation: the win/lose screen keeps the last drawn frame as its
    // background, so frames must be drawn after a defeated player is recoloured
    m_missionFlow->checkWinOrFail();

    if (m_TIMER_evaluatePlayerStatus > 0) {
        m_TIMER_evaluatePlayerStatus--;
    }
    else {
        // TODO: Better way is with events (ie created/destroyed). However, there is no such
        // bookkeeping per player *yet*. So instead, for now, we "poll" for this data.
        for (int i = 0; i < MAX_PLAYERS; i++) {
            cPlayer* player = m_objects->getPlayer(i);
            bool isAlive = player->isAlive();
            // evaluate all players regardless if they are alive or not (who knows, they became alive?)
            bool isStillAlive = player->evaluateStillAlive();

            if (isAlive && !isStillAlive) {
                Logger::info(COMP_GAME, "evaluatePlayerStatus",
                    "Player {} ({}) marked defeated: no alive structures or non-carried ground units remain.",
                    player->getId(), player->getHouseName());
                onPlayerDefeated(player);
            }
            // TODO: event : Player joined/became alive, etc?
        }
        m_TIMER_evaluatePlayerStatus = 5;
    }
}

void cGamePlaying::drawCombatMouse() const
{
    if (m_mouse->isBoxSelecting()) {
        m_sdlDrawer->renderRectColor(m_mouse->getBoxSelectRectangle(), m_screenFader->getColorFadeSelectedLimited(Color::White, 0.5f));
    }

    if (m_mouse->isMapScrolling()) {
        cPoint startPoint = m_mouse->getDragLineStartPoint();
        cPoint endPoint = m_mouse->getDragLineEndPoint();
        m_sdlDrawer->renderLine(startPoint.x, startPoint.y, endPoint.x, endPoint.y, m_screenFader->getColorFadeSelectedLimited(Color::White, 0.5f));
    }

    if (m_settings->isDebugMode()) {
        int mouseCell = m_objects->getPlayer(HUMAN)->getGameControlsContext()->getMouseCell();
        m_textDrawer->drawText(0, cSideBar::TopBarHeight + 1, std::format("MouseCell {}", mouseCell));
    }
}

void cGamePlaying::drawTextFps() const
{
    m_textDrawer->drawText(180,8, Color::Black, std::format("FPS/REST: {}/{}", m_timeManager->getFps(), m_timeManager->getWaitingTime()), false);
}

void cGamePlaying::drawTextTime() const
{
    auto time = m_timeManager->getCurrentTime();
    m_textDrawer->drawText(m_settings->getScreenW() - cSideBar::SidebarWidth - 75, cSideBar::TopBarHeight + 1, Color::White, time);
    time = m_timeManager->getCurrentTimer();
    m_textDrawer->drawText(m_settings->getScreenW() - cSideBar::SidebarWidth - 75, cSideBar::TopBarHeight + 1 + 15, Color::White, time);
}

void cGamePlaying::missionInit()
{
    m_objects->getMap()->thinkSlow();
    m_TIMER_evaluatePlayerStatus = 5;
    m_controlledPlayer = m_objects->getPlayer(HUMAN);
}


void cGamePlaying::onKeyDownGamePlaying(const cKeyboardEvent &event)
{
    const cPlayer* humanPlayer = m_objects->getPlayer(HUMAN);

    int iGroup = event.getAssignGroupNumber();
    if (iGroup > 0) {
        humanPlayer->markUnitsForGroup(iGroup);
    }

    if (m_settings->isDebugMode()) { // debug mode has additional keys
        if (event.hasKey(SDL_SCANCODE_TAB)) {
            onKeyDownDebugMode(event);
        }

        if (event.isAction(eKeyAction::DEBUG_CLEAR_SHROUD_AT_CURSOR)) {
            int mouseCell = humanPlayer->getGameControlsContext()->getMouseCell();
            if (mouseCell > -1) {
                m_objects->getMap()->clearShroud(mouseCell, 6, HUMAN);
            }
        }
    }

    if (!m_trackedUnitIds.empty() &&
        (event.isAction(eKeyAction::SCROLL_LEFT) || event.isAction(eKeyAction::SCROLL_RIGHT) ||
         event.isAction(eKeyAction::SCROLL_UP)   || event.isAction(eKeyAction::SCROLL_DOWN))) {
        m_trackedUnitIds.clear();
    }

    if (event.isAction(eKeyAction::ZOOM_RESET)) {
        m_mapCamera->resetZoom();
    }

    if (event.isAction(eKeyAction::CENTER_ON_HOME)) {
        m_mapCamera->centerAndJumpViewPortToCell(m_controlledPlayer->getFocusCell());
    }

    if (event.isAction(eKeyAction::CENTER_ON_STRUCTURE)) {
        cAbstractStructure *selectedStructure = m_controlledPlayer->getSelectedStructure();
        if (selectedStructure) {
            m_mapCamera->centerAndJumpViewPortToCell(selectedStructure->getCell());
        }
    }

    if (event.isAction(eKeyAction::OPEN_MENU)) {
        m_stateTransitions->setNextState(eGameState::OPTIONS);
    }

    if (event.isAction(eKeyAction::TOGGLE_FPS)) {
        m_settings->setDrawFps(true);
    }
}


void cGamePlaying::onKeyPressedGamePlaying(const cKeyboardEvent &event)
{
    cPlayer* humanPlayer = m_objects->getPlayer(HUMAN);

    if (m_settings->isDebugMode() && event.isAction(eKeyAction::DEBUG_TOGGLE_AI_FREEZE)) {
        m_settings->setAiFrozen(!m_settings->isAiFrozen());
        m_eventEmitter->emit(s_GameEvent{
            .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
            .data = NotificationEvent{
                .message = m_settings->isAiFrozen() ? "AI frozen" : "AI unfrozen",
                .type = eNotificationType::PRIORITY,
            }
        });
    }

    int bookmarkNumber = event.getSaveViewportBookmarkNumber();
    if (bookmarkNumber > 0) {
        m_eventEmitter->emit(s_GameEvent{
            .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
            .data = NotificationEvent{
                .message = std::format("Viewport bookmark {} set", bookmarkNumber),
                .type = eNotificationType::PRIORITY,
            }
        });
    }

    if (event.isAction(eKeyAction::TRACK_UNIT)) {
        if (!m_trackedUnitIds.empty()) {
            m_trackedUnitIds.clear();
        } else {
            auto selected = m_objects->getPlayer(HUMAN)->getSelectedUnits();
            if (!selected.empty()) {
                m_trackedUnitIds = selected;
            }
        }
    }

    int iGroup = event.getGroupNumber();
    if (iGroup > 0) {
        Uint32 now = SDL_GetTicks();
        bool doublePress = (iGroup == m_lastGroupKeyPressed &&
                            now - m_lastGroupKeyPressedTick < 400u);
        m_lastGroupKeyPressed = iGroup;
        m_lastGroupKeyPressedTick = now;

        if (doublePress) {
            auto unitIds = humanPlayer->getAllMyUnitsForGroupNr(iGroup);
            if (!unitIds.empty()) {
                cExpandingRectangle bounds;
                for (int id : unitIds) {
                    cUnit* u = m_objects->getUnit(id);
                    bounds.expand(u->getPosX(), u->getPosY());
                }
                bounds.expandBy(3 * TILESIZE_WIDTH_PIXELS);
                m_mapCamera->zoomOutToFit(bounds);
                centerCameraOnUnits(unitIds);
            }
        }
    }

    if (event.isAction(eKeyAction::TOGGLE_FPS)) {
        m_settings->setDrawFps(false);
    }

    if (event.isAction(eKeyAction::TOGGLE_TIME_DISPLAY)) {
        m_settings->setDrawTime(! m_settings->shouldDrawTime());
    }

    if (event.isAction(eKeyAction::DEPLOY_UNIT)) {
        for (int i = 0; i < m_objects->getUnitsSize(); i++) {
            cUnit *u = m_objects->getUnit(i);
            if (u->isSelected() && u->iType == unitTypeID::MCV && u->getPlayer()->isHuman()) {
                bool canPlace = u->getPlayer()->canPlaceStructureAt(u->getCell(), structureID::CONSTYARD, u->iID).success;
                if (canPlace) {
                    // at the structure cap the Construction Yard can't be created; keep the MCV (and any other selected ones)
                    if (m_structureFactory->isStructureLimitReached()) {
                        m_eventEmitter->emit(s_GameEvent{
                            .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
                            .data = NotificationEvent{
                                .message = "Cannot deploy: maximum number of structures reached.",
                                .type = eNotificationType::BAD,
                            }
                        });
                        break;
                    }
                    int iLocation = u->getCell();
                    u->die(false, false);
                    humanPlayer->placeStructure(iLocation, structureID::CONSTYARD, 100);
                }
            }
        }
    }

    if (event.isAction(eKeyAction::CENTER_ON_HOME)) {
        m_mapCamera->centerAndJumpViewPortToCell(m_controlledPlayer->getFocusCell());
    }

    if (event.isAction(eKeyAction::CENTER_ON_STRUCTURE)) {
        cAbstractStructure *selectedStructure = m_controlledPlayer->getSelectedStructure();
        if (selectedStructure) {
            m_mapCamera->centerAndJumpViewPortToCell(selectedStructure->getCell());
        }
    }

    cAbstractStructure *selectedStructure = humanPlayer->getSelectedStructure();
    if (selectedStructure) {
        if (event.isAction(eKeyAction::DEPLOY_UNIT)) {
            if (selectedStructure->getType() == structureID::REPAIR) {
                s_GameEvent deployEvent {
                    .eventType = eGameEventType::GAME_EVENT_DEPLOY_UNIT,
                    .data = CommonEvent {
                        .entityType = eBuildType::UNKNOWN,
                        .player = humanPlayer
                    }
                };
                selectedStructure->onNotifyGameEvent(deployEvent);
            }
        }
        if (event.isAction(eKeyAction::SET_PRIMARY)) {
            humanPlayer->setPrimaryBuildingForStructureType(selectedStructure->getType(), selectedStructure->getStructureId());
        }
    }
}

void cGamePlaying::tryDebugSwitchToPlayer(int playerIndex)
{
    cPlayer *targetPlayer = m_objects->getPlayer(playerIndex);
    if (targetPlayer->getHouse() == houseID::GENERALHOUSE || !targetPlayer->isAlive()) {
        // m_controlledPlayer->addNotification(
        //     std::format("Player {} is not active.", playerIndex), eNotificationType::NEUTRAL);
        const s_GameEvent newEvent {
            .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
            .data = NotificationEvent {
                .message = std::format("Player {} is not active.", playerIndex),
                .type = eNotificationType::NEUTRAL,
            }
        };                
        m_eventEmitter->emit(newEvent);
        return;
    }
    m_controlledPlayer->deselectAllUnits();
    m_controlledPlayer->selected_structure = -1;
    m_controlledPlayer = targetPlayer;
    m_drawManager->setPlayerToDraw(m_controlledPlayer);
    m_scenarioFlow->setPlayerToInteractFor(m_controlledPlayer);

    const s_GameEvent newEvent {
        .eventType = eGameEventType::GAME_EVENT_NOTIFICATION,
        .data = NotificationEvent {
            .message = std::format("Switched to player {}", playerIndex),
            .type = eNotificationType::NEUTRAL,
        }
    };
    m_eventEmitter->emit(newEvent);
}

void cGamePlaying::onKeyDownDebugMode(const cKeyboardEvent &event)
{
    const cPlayer *humanPlayer = m_objects->getPlayer(HUMAN);

    eKeyAction switchAction = eKeyAction::DEBUG_SWITCH_PLAYER_0;
    int switchTarget = -1;
    if (event.isAction(eKeyAction::DEBUG_SWITCH_PLAYER_0)) {
        switchAction = eKeyAction::DEBUG_SWITCH_PLAYER_0;
        switchTarget = 0;
    } else if (event.isAction(eKeyAction::DEBUG_SWITCH_PLAYER_1)) {
        switchAction = eKeyAction::DEBUG_SWITCH_PLAYER_1;
        switchTarget = 1;
    } else if (event.isAction(eKeyAction::DEBUG_SWITCH_PLAYER_2)) {
        switchAction = eKeyAction::DEBUG_SWITCH_PLAYER_2;
        switchTarget = 2;
    } else if (event.isAction(eKeyAction::DEBUG_SWITCH_PLAYER_3)) {
        switchAction = eKeyAction::DEBUG_SWITCH_PLAYER_3;
        switchTarget = 3;
    }

    if (switchTarget >= 0) {
        if (!m_lastDebugSwitchAction || m_lastDebugSwitchAction != switchAction) {
            m_lastDebugSwitchAction = switchAction;
            tryDebugSwitchToPlayer(switchTarget);
        }
    } else {
        m_lastDebugSwitchAction.reset(); // no switch key held: allow next press
    }

    if (event.isAction(eKeyAction::DEBUG_WIN)) {
        m_missionFlow->setWon();
    }

    if (event.isAction(eKeyAction::DEBUG_LOSE)) {
        m_missionFlow->setLost();
    }

    if (event.isAction(eKeyAction::DEBUG_GIVE_CREDITS)) {
        for (int i = 0; i < AI_WORM; i++) {
            m_objects->getPlayer(i)->setCredits(5000);
        }
    }

    if (event.isAction(eKeyAction::DEBUG_DESTROY_AT_CURSOR)) {
        int mc = m_controlledPlayer->getGameControlsContext()->getMouseCell();
        if (mc > -1) {
            int idOfUnitAtCell = m_objects->getMap()->getCellIdUnitLayer(mc);
            if (idOfUnitAtCell > -1) {
                m_objects->getUnit(idOfUnitAtCell)->die(true, false);
            }

            int idOfStructureAtCell = m_objects->getMap()->getCellIdStructuresLayer(mc);
            if (idOfStructureAtCell > -1) {
                m_objects->getStructures()[idOfStructureAtCell]->die();
            }

            idOfUnitAtCell = m_objects->getMap()->getCellIdWormsLayer(mc);
            if (idOfUnitAtCell > -1) {
                m_objects->getUnit(idOfUnitAtCell)->die(false, false);
            }
        }
    }

    if (event.isAction(eKeyAction::DEBUG_DAMAGE_AT_CURSOR)) {
        int mc = humanPlayer->getGameControlsContext()->getMouseCell();
        if (mc > -1) {
            int idOfUnitAtCell = m_objects->getMap()->getCellIdUnitLayer(mc);
            if (idOfUnitAtCell > -1) {
                cUnit *pUnit = m_objects->getUnit(idOfUnitAtCell);
                int damageToTake = pUnit->getHitPoints() - 25;
                if (damageToTake > 0) {
                    pUnit->takeDamage(damageToTake, -1, -1);
                }
            }
        }
    } else if (event.isAction(eKeyAction::DEBUG_REVEAL_MAP)) {
        m_objects->getMap()->clear_all(m_controlledPlayer->getId());
    }

    if (event.isAction(eKeyAction::DEBUG_KILL_CARRYALLS)) {
        const std::vector<int> &myUnitsForType = humanPlayer->getAllMyUnitsForType(unitTypeID::CARRYALL);
        for (auto &unitId : myUnitsForType) {
            cUnit *pUnit = m_objects->getUnit(unitId);
            pUnit->die(true, false);
        }
    }

    if (event.isAction(eKeyAction::DEBUG_SPAWN_ORNITHOPTER)) {
        int mc = m_controlledPlayer->getGameControlsContext()->getMouseCell();
        cUnits::unitCreate(m_objects, m_info, m_eventEmitter, mc, unitTypeID::ORNITHOPTER, m_controlledPlayer->getId(), false, false);
    }

    if (event.isAction(eKeyAction::DEBUG_SPAWN_WORM)) {
        int mc = humanPlayer->getGameControlsContext()->getMouseCell();
        cUnits::unitCreate(m_objects, m_info, m_eventEmitter, mc, unitTypeID::SANDWORM, AI_WORM, false, false);
    }
}

void cGamePlaying::onEventEntityDestroyed(const CommonEvent &event)
{
    if (event.entityType != eBuildType::STRUCTURE) {
        return;
    }

    const auto structureInfo = (*m_info->getStructureInfos())[toStructureID(event.entitySpecificType)];
    unitTypeID unitTypeToSpawn = structureInfo.uponDestructionSpawnUnitType;
    if (unitTypeToSpawn == unitTypeID::INVALID) {
        return;
    }

    int minAmountOfUnitsToSpawnPotentially = structureInfo.uponDestructionSpawnUnitAmountMin;
    int maxAmountOfUnitsToSpawnPotentially = structureInfo.uponDestructionSpawnUnitAmountMax;

    int amountOfUnitsToSpawn = RNG::genInt(minAmountOfUnitsToSpawnPotentially, maxAmountOfUnitsToSpawnPotentially);

    int widthInCells = structureInfo.bmp_width / 32;
    int heightInCells = structureInfo.bmp_height / 32;

    int cellX = m_objects->getMapGeometry()->getCellX(event.atCell);
    int cellY = m_objects->getMapGeometry()->getCellY(event.atCell);

    for (int i = 0; i < amountOfUnitsToSpawn; i++) {
        int randomX = cellX + RNG::genIntMaxExcl(0, widthInCells);
        int randomY = cellY + RNG::genIntMaxExcl(0, heightInCells);
        cUnits::unitCreate(
            m_objects, m_info, m_eventEmitter,
            m_objects->getMapGeometry()->makeCell(randomX, randomY),
            unitTypeToSpawn,
            event.player->getId(),
            false,
            false,
            RNG::genDouble(0.3, 0.8)
        );
    }
}

void cGamePlaying::onEventCreateUnit(const DeployUnitEvent &event)
{
    if (event.iCell < 0 || event.unitType == unitTypeID::INVALID || event.iPlayer < 0) {
        Logger::error(COMP_GAME, "onEventCreateUnit", "Invalid event received to create unit of type {} at cell {} for player {}. Ignoring.", std::to_underlying(event.unitType), event.iCell, event.iPlayer);
        return;
    }

    int id = cUnits::unitCreate(
        m_objects, m_info, m_eventEmitter,
        event.iCell,
        event.unitType,
        event.iPlayer,
        event.bOnStart,
        event.isReinforcement,
        event.hpPercentage
    );

    if (id < 0) {
        Logger::error(COMP_GAME, "onEventCreateUnit", "Failed to create unit of type {} at cell {} for player {}", std::to_underlying(event.unitType), event.iCell, event.iPlayer);
    }
    else {
        Logger::info(COMP_GAME, "onEventCreateUnit", "Successfully created unit of type {} at cell {} for player {}, id={}", event.unitType, event.iCell, event.iPlayer, id);
        if (event.moveToCell > -1) {
            m_objects->getUnit(id)->move_to(event.moveToCell, -1, INTENT_MOVE);
        }
    }
}

void cGamePlaying::onEventSpecialLaunch(const LaunchDeathHandEvent &event)
{
    cBuildingListItem *itemToDeploy = event.itemToLaunch;
    int iMouseCell = event.targetCell;
    cPlayer *player = event.player;

    if (itemToDeploy->isTypeSpecial()) {
        const s_SpecialInfo &special = itemToDeploy->getSpecialInfo();

        int deployCell = -1;
        if (special.deployTargetType == eDeployTargetType::TARGET_SPECIFIC_CELL) {
            deployCell = iMouseCell;
        }
        else if (special.deployTargetType == eDeployTargetType::TARGET_INACCURATE_CELL) {
            int precision = special.deployTargetPrecision;
            int mouseCellX = m_objects->getMapGeometry()->getCellX(iMouseCell) - precision;
            int mouseCellY = m_objects->getMapGeometry()->getCellY(iMouseCell) - precision;

            int posX = mouseCellX + RNG::rnd((precision * 2) + 1);
            int posY = mouseCellY + RNG::rnd((precision * 2) + 1);
            cPoint::split(posX, posY) = m_objects->getMapGeometry()->fixCoordinatesToBeWithinPlayableMap(posX, posY);

            Logger::info(COMP_GAME, "cGamePlaying", "eDeployTargetType::TARGET_INACCURATE_CELL, mouse cell X,Y = {},{} - target pos ={},{} - precision {}",
                         mouseCellY, mouseCellY, posX, posY, precision);

            deployCell = m_objects->getMapGeometry()->makeCell(posX, posY);
        }

        if (special.providesType == eBuildType::BULLET) {
            int structureId = m_structureUtils->findStructureBy(player->getId(), special.deployAtStructure);
            if (structureId > -1) {
                cAbstractStructure *pStructure = m_objects->getStructures()[structureId];
                if (pStructure && pStructure->isValid()) {
                    m_audioContext->playSound(m_placeSound);
                    createBullet(special.providesTypeId, pStructure->getCell(), deployCell, -1, structureId, m_objects, m_info, m_audioContext, m_mapCamera);

                    const s_GameEvent launchedEvent{
                        .eventType = eGameEventType::GAME_EVENT_SPECIAL_LAUNCHED,
                        .data = BuildingEvent{
                            .entityType = itemToDeploy->getBuildType(),
                            .player = pStructure->getPlayer(),
                            .entitySpecificType = itemToDeploy->getBuildId(),
                            .buildingListItem = itemToDeploy
                        }
                    };
                    m_eventEmitter->emit(launchedEvent);
                }
            }
        }
    }

    itemToDeploy->decreaseTimesToBuild();
    itemToDeploy->setDeployIt(false);
    itemToDeploy->cancelBuilding();
    if (itemToDeploy->getTimesToBuild() < 1) {
        player->getItemBuilder()->removeItemFromList(itemToDeploy);
    }

    if (player) {
        player->getGameControlsContext()->toPreviousState();
    }

    const s_GameEvent finishedEvent{
        .eventType = eGameEventType::GAME_EVENT_LIST_ITEM_FINISHED,
        .data = BuildingEvent{
            .entityType = itemToDeploy->getBuildType(),
            .player = player,
            .entitySpecificType = itemToDeploy->getBuildId()
        }
    };
    m_eventEmitter->emit(finishedEvent);
}

void cGamePlaying::update()
{
    for (auto* pPlayer : m_objects->getPlayers()) {
        pPlayer->update();
    }
}
