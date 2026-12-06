/**
 * @file cStructureFactory.h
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

#include <memory>

#include "include/definitions.h"
#include "gameobjects/structures/StructureID.hpp"

class cAbstractStructure;

class cGameObjectContext;
class cInfoContext;
class cMapCamera;
class cGameSettings;
class cStructureUtils;
class cEventEmitter;
class SDLDrawer;
struct sGameServices;

class cStructureFactory {
public:
    cStructureFactory();

    ~cStructureFactory();

    void serviceInit(sGameServices *services);

    void deleteStructureInstance(cAbstractStructure *pStructure);

    cAbstractStructure *createStructure(int iCell, structureID iStructureType, int iPlayer, int iPercent = 100);

    // cAbstractStructure *createStructure(int iCell, structureID iStructureType, int iPlayer);

    int getFreeSlot();

    bool isStructureLimitReached();
    static bool isModifyingTerrain(structureID buildId);

    void deleteAllExistingStructures();

    void clearFogForStructureType(int iCell, cAbstractStructure *str);

    void clearFogForStructureType(int iCell, structureID iStructureType, int iSight, int iPlayer);

    void createSlabForStructureType(int iCell, structureID iStructureType);

    void updatePlayerCatalogAndPlaceNonStructureTypeIfApplicable(int iCell, structureID iStructureType, int iPlayer);

    int getSlabStatus(int iCell, structureID iStructureType);

    void slabStructure(int iCll, structureID iStructureType, int iPlayer);

private:
    cGameObjectContext *m_objects = nullptr;
    cInfoContext *m_info = nullptr;
    cMapCamera *m_mapCamera = nullptr;
    cGameSettings *m_settings = nullptr;
    cStructureUtils *m_structureUtils = nullptr;
    cEventEmitter *m_eventEmitter = nullptr;
    sGameServices *m_services = nullptr;
    SDLDrawer *m_renderer = nullptr;

    std::unique_ptr<cAbstractStructure> createStructureInstance(structureID type);
};
