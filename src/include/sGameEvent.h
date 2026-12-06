/**
 * @file sGameEvent.h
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

#include "include/enums/BuildEnums.h"
#include "eNotificationType.h"
#include "eGameEventType.h"


#include <format>

#include <string>
#include <variant>
#include "gameobjects/units/UnitTypeID.hpp"

class cPlayer;
class cBuildingList;
class cBuildingListItem;

// GAME_EVENT_DEPLOY_UNIT
struct DeployUnitEvent {
    int iCell = -1;
    unitTypeID unitType = unitTypeID::INVALID;
    int iPlayer = -1;
    bool bOnStart = false;
    bool isReinforcement = false;
    float hpPercentage = 1.0F;
    int moveToCell = -1;  // when > -1 the new unit drives there
};

// GAME_EVENT_SPECIAL_LAUNCH
struct LaunchDeathHandEvent {
    int targetCell = -1;
    cBuildingListItem* itemToLaunch = nullptr;
    cPlayer* player = nullptr;
    int playerID = -1; // for looging purposes, as player pointer might not always be available
};

// GAME_EVENT_DAMAGED
struct DamagedEvent {
    eBuildType entityType = eBuildType::UNKNOWN; //kind of entity this applies to.
    int entityID = -1;
    cPlayer *player = nullptr;
    int entitySpecificType = -1; // type of <entityType>, ie, if entityType is STRUCTURE. This value can be CONSTYARD
    int atCell = -1;
    int originId = -1; // in case GAME_EVENT_DAMAGED, this is the id that inflicted damage
    eBuildType originType = eBuildType::UNKNOWN; // in case GAME_EVENT_DAMAGED, this is the kind of entity that inflicted damage
    int damage = 0; // amount of damage inflicted by this hit
};

// BUILDING_EVENT
struct BuildingEvent {
    eBuildType entityType;  //kind of entity this applies to.
    cPlayer *player = nullptr;
    int entitySpecificType = -1; // type of <entityType>, ie, if entityType is STRUCTURE. This value can be CONSTYARD
    cBuildingListItem *buildingListItem = nullptr; // if buildingListItem is ready (special, or not)
    cBuildingList *buildingList = nullptr; // in case buildingList is available (or not)
};

// COMMON_EVENT
struct CommonEvent {
    /**
     * kind of entity this applies to.
     * In case of eventType == DISCOVERED, this is the entityType being discovered
     * In case of eventType == GAME_EVENT_DAMAGED, this is the entityType being damaged
     */    
    eBuildType entityType = eBuildType::UNKNOWN;  //kind of entity this applies to.
    /**
     * which entity? (ID),
     * in case of eventType == DISCOVERED, this is the entityID being discovered
     */    
    int entityID = -1;
    /**
     * If eventType == CREATED/DESTROYED/DEVIATED/DAMAGED refers to player of entity.
     * If eventType == DISCOVERED then this player refers to the player who has discovered the entity.
     */    
    cPlayer *player = nullptr;
    int entitySpecificType = -1; // type of <entityType>, ie, if entityType is STRUCTURE. This value can be CONSTYARD
    int atCell = -1;        // if applicable (== > -1) where on the map did this event happen?
    bool isReinforce = false;       // only applicable for UNIT and CREATED events. So we can distinguish between 'normal' CREATED units and reinforced units.
    /**
     * If eventType == DESTROYED, who dealt the killing blow (id + kind). -1 / UNKNOWN if there
     * was no attacker (e.g. self-destruct, sandworm, debug kill).
     */
    int originId = -1;
    eBuildType originType = eBuildType::UNKNOWN;
    int damage = 0; // if eventType == DESTROYED, the amount of the killing blow
};

// NOTIFICATION_EVENT
struct NotificationEvent {
    std::string message;
    eNotificationType type = eNotificationType::NEUTRAL;
    cPlayer *player = nullptr;
};

// GAME_EVENT_SPICE_HARVESTED
struct SpiceHarvestedEvent {
    cPlayer &player; // player who owns the refinery that received the spice (a reference: it cannot be left unset)
    int amount = 0;
};

struct s_GameEvent {
    eGameEventType eventType = eGameEventType::GAME_EVENT_NONE;
    using GameEventData = std::variant<std::monostate, DeployUnitEvent, LaunchDeathHandEvent, 
                            DamagedEvent, BuildingEvent, CommonEvent, NotificationEvent, SpiceHarvestedEvent>;
    GameEventData data = std::monostate{};

    static const char *toString(const eGameEventType &eventType);

    static const std::string toString(const s_GameEvent &event);
};
