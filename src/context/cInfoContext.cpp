/**
 * @file cInfoContext.cpp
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

#include "context/cInfoContext.h"
#include "gameobjects/structures/StructureID.hpp"

#include <stdexcept>

#include "gameobjects/projectiles/cBulletInfos.h"
#include "gameobjects/particles/cParticleInfos.h"
#include "gameobjects/structures/cStructureInfo.h"
#include "gameobjects/cSpecialInfos.h"
#include "gameobjects/cUpgradeInfo.h"
#include "gameobjects/units/cUnitInfos.h"
#include "gameobjects/sTerrainInfo.h"
#include "utils/techtree/TechTree.hpp"

cInfoContext::cInfoContext() = default;

cInfoContext::~cInfoContext() {
}

void cInfoContext::setParticleInfos(std::unique_ptr<cParticleInfos> particleInfos) {
    if (!particleInfos) {
        throw std::runtime_error("cParticleInfos is not initialized!");
    }
    m_particleInfos = std::move(particleInfos);
}

cParticleInfos* cInfoContext::getParticleInfos() const {
    return m_particleInfos.get();
}

void cInfoContext::setStructureInfos(std::unique_ptr<cStructureInfos> structureInfos) {
    if (!structureInfos) {
        throw std::runtime_error("cStructureInfos is not initialized!");
    }
    m_structureInfos = std::move(structureInfos);
}

cStructureInfos* cInfoContext::getStructureInfos() const {
    return m_structureInfos.get();
}

void cInfoContext::setBulletInfos(std::unique_ptr<cBulletInfos> bulletInfos) {
    if (!bulletInfos) {
        throw std::runtime_error("cBulletInfos is not initialized!");
    }
    m_bulletInfos = std::move(bulletInfos);
}

cBulletInfos* cInfoContext::getBulletInfos() const {
    return m_bulletInfos.get();
}

void cInfoContext::setSpecialInfos(std::unique_ptr<cSpecialInfos> specialInfos) {
    if (!specialInfos) {
        throw std::runtime_error("cSpecialInfos is not initialized!");
    }
    m_specialInfos = std::move(specialInfos);
}

cSpecialInfos* cInfoContext::getSpecialInfos() const {
    return m_specialInfos.get();
}

void cInfoContext::setUpgradeInfos(std::unique_ptr<cUpgradeInfos> upgradeInfos) {
    if (!upgradeInfos) {
        throw std::runtime_error("cUpgradeInfos is not initialized!");
    }
    m_upgradeInfos = std::move(upgradeInfos);
}

cUpgradeInfos* cInfoContext::getUpgradeInfos() const {
    return m_upgradeInfos.get();
}

void cInfoContext::setUnitInfos(std::unique_ptr<cUnitInfos> unitInfos) {
    if (!unitInfos) {
        throw std::runtime_error("cUnitInfos is not initialized!");
    }
    m_unitInfos = std::move(unitInfos);
}

void cInfoContext::setTerrainInfo(std::unique_ptr<s_TerrainInfo> terrainInfo) {
    if (!terrainInfo) {
        throw std::runtime_error("s_TerrainInfo is not initialized!");
    }
    m_terrainInfo = std::move(terrainInfo);
}

s_TerrainInfo* cInfoContext::getTerrainInfo() const {
    return m_terrainInfo.get();
}

void cInfoContext::setAiParameters(const brains::s_AiParameters& aiParameters) {
    m_aiParameters = aiParameters;
}

const brains::s_AiParameters& cInfoContext::getAiParameters() const {
    return m_aiParameters;
}

void cInfoContext::setSandwormRules(brains::AIRuleSet rules) {
    m_sandwormRules = std::move(rules);
}

const brains::AIRuleSet& cInfoContext::getSandwormRules() const {
    return m_sandwormRules;
}

void cInfoContext::initializeDefaultInfos()
{
    setBulletInfos(std::make_unique<cBulletInfos>());
    setSpecialInfos(std::make_unique<cSpecialInfos>());
    setUpgradeInfos(std::make_unique<cUpgradeInfos>());
    setUnitInfos(std::make_unique<cUnitInfos>());
    setStructureInfos(std::make_unique<cStructureInfos>());
    setParticleInfos(std::make_unique<cParticleInfos>());
    setTerrainInfo(std::make_unique<s_TerrainInfo>());
}

cUnitInfos* cInfoContext::getUnitInfos() const {
    return m_unitInfos.get();
}

s_ParticleInfo& cInfoContext::getParticleInfo(int i) const {
    return (*m_particleInfos)[i];
}

s_StructureInfo& cInfoContext::getStructureInfo(structureID id) const {
    return (*m_structureInfos)[id];
}

s_BulletInfo& cInfoContext::getBulletInfo(int i) const {
    return (*m_bulletInfos)[i];
}

s_SpecialInfo& cInfoContext::getSpecialInfo(int i) const {
    return (*m_specialInfos)[i];
}

s_UpgradeInfo& cInfoContext::getUpgradeInfo(upgradeTypeID id) const {
    return (*m_upgradeInfos)[id];
}

s_UnitInfo& cInfoContext::getUnitInfo(unitTypeID i) const {
    return (*m_unitInfos)[i];
}
void cInfoContext::setTechTree(houseID house, TechTreeKind kind, std::unique_ptr<TechTree> techTree) {
    if (!techTree) {
        throw std::runtime_error("TechTree is not initialized!");
    }
    m_techTrees[{house, kind}] = std::move(techTree);
}

const TechTree* cInfoContext::getTechTree(houseID house, TechTreeKind kind) const {
    const auto found = m_techTrees.find({house, kind});
    if (found == m_techTrees.end()) return nullptr;
    return found->second.get();
}

const TechNode* cInfoContext::findUnitNode(houseID house, unitTypeID unitType) const {
    for (const TechTreeKind kind : {TechTreeKind::PLAYER, TechTreeKind::CAMPAIGN}) {
        const TechTree* techTree = getTechTree(house, kind);
        if (techTree == nullptr) continue;
        const TechNode* node = techTree->findUnit(unitType);
        if (node != nullptr) return node;
    }
    return nullptr;
}

void cInfoContext::setEmptyRules(brains::AIRuleSet rules) {
    m_emptyRules = std::move(rules);
}

const brains::AIRuleSet& cInfoContext::getEmptyRules() const {
    return m_emptyRules;
}

void cInfoContext::setCampaignRules(houseID house, brains::AIRuleSet rules) {
    m_campaignRules[house] = std::move(rules);
}

const brains::AIRuleSet& cInfoContext::getCampaignRules(houseID house) const {
    auto found = m_campaignRules.find(house);
    if (found == m_campaignRules.end()) {
        found = m_campaignRules.find(houseID::ATREIDES);
    }
    return found != m_campaignRules.end() ? found->second : m_emptyRules;
}

void cInfoContext::setSkirmishRules(brains::AIRuleSet rules) {
    m_skirmishRules = std::move(rules);
}

const brains::AIRuleSet& cInfoContext::getSkirmishRules() const {
    return m_skirmishRules;
}

void cInfoContext::setSkirmishBrainRules(houseID house, brains::AIRuleSet rules) {
    m_skirmishBrainRules[house] = std::move(rules);
}

const brains::AIRuleSet& cInfoContext::getSkirmishBrainRules(houseID house) const {
    auto found = m_skirmishBrainRules.find(house);
    if (found == m_skirmishBrainRules.end()) {
        found = m_skirmishBrainRules.find(houseID::ATREIDES);
    }
    return found != m_skirmishBrainRules.end() ? found->second : m_emptyRules;
}
