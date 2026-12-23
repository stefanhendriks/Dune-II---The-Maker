/**
 * @file cInfoContext.h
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

#include <map>
#include <memory>
#include <string>
#include <utility>

#include "gameobjects/players/brains/sAiParameters.h"
#include "gameobjects/players/brains/AIRule.hpp"
#include "gameobjects/players/HouseID.hpp"
#include "utils/techtree/TechTreeKind.hpp"
#include "gameobjects/structures/StructureID.hpp"
#include "gameobjects/UpgradeTypeID.hpp"
#include "gameobjects/units/UnitTypeID.hpp"

class cParticleInfos;
class cStructureInfos;
class cBulletInfos;
class cSpecialInfos;
class cUpgradeInfos;
class cUnitInfos;
class TechTree;
struct TechNode;
struct s_TerrainInfo;
struct s_ParticleInfo;
struct s_StructureInfo;
struct s_BulletInfo;
struct s_SpecialInfo;
struct s_UpgradeInfo;
struct s_UnitInfo;

class cInfoContext {
public:
    cInfoContext();
    ~cInfoContext();

    void setParticleInfos(std::unique_ptr<cParticleInfos> particleInfos);
    cParticleInfos* getParticleInfos() const;
    void setStructureInfos(std::unique_ptr<cStructureInfos> structureInfos);
    cStructureInfos* getStructureInfos() const;
    void setBulletInfos(std::unique_ptr<cBulletInfos> bulletInfos);
    cBulletInfos* getBulletInfos() const;
    void setSpecialInfos(std::unique_ptr<cSpecialInfos> specialInfos);
    cSpecialInfos* getSpecialInfos() const;
    void setUpgradeInfos(std::unique_ptr<cUpgradeInfos> upgradeInfos);
    cUpgradeInfos* getUpgradeInfos() const;
    void setUnitInfos(std::unique_ptr<cUnitInfos> unitInfos);
    cUnitInfos* getUnitInfos() const;
    void setTerrainInfo(std::unique_ptr<s_TerrainInfo> terrainInfo);
    s_TerrainInfo* getTerrainInfo() const;
    void setAiParameters(const brains::s_AiParameters& aiParameters);
    const brains::s_AiParameters& getAiParameters() const;
    void setSandwormRules(brains::AIRuleSet rules);
    const brains::AIRuleSet& getSandwormRules() const;
    void setEmptyRules(brains::AIRuleSet rules);
    const brains::AIRuleSet& getEmptyRules() const;
    // the campaign rules of a house; a house without its own gets those of the Atreides
    void setCampaignRules(houseID house, brains::AIRuleSet rules);
    const brains::AIRuleSet& getCampaignRules(houseID house) const;
    // the directory the rule files were read from, for the rule files that are loaded while playing.
    // "." (the working directory) as long as it is not set.
    void setRulesDirectory(std::string directory) {
        m_rulesDirectory = std::move(directory);
    }
    const std::string& getRulesDirectory() const {
        return m_rulesDirectory;
    }
    // the rules the skirmish brain runs next to its own code
    void setSkirmishRules(brains::AIRuleSet rules);
    const brains::AIRuleSet& getSkirmishRules() const;
    // the rules of the rules brain when it plays a whole skirmish, per house; a house without its own gets those of the Atreides
    void setSkirmishBrainRules(houseID house, brains::AIRuleSet rules);
    const brains::AIRuleSet& getSkirmishBrainRules(houseID house) const;
    // The tech tree (unlock rules) of a house, nullptr when the house has none
    void setTechTree(houseID house, TechTreeKind kind, std::unique_ptr<TechTree> techTree);
    const TechTree* getTechTree(houseID house, TechTreeKind kind) const;
    // The node of a unit type for a house. Units that only come with an upgrade are not in the player tree, but are in the campaign tree.
    const TechNode* findUnitNode(houseID house, unitTypeID unitType) const;
    void initializeDefaultInfos();

    // Convenience getters for individual elements
    s_ParticleInfo& getParticleInfo(int i) const;
    s_StructureInfo& getStructureInfo(structureID id) const;
    s_BulletInfo& getBulletInfo(int i) const;
    s_SpecialInfo& getSpecialInfo(int i) const;
    s_UpgradeInfo& getUpgradeInfo(upgradeTypeID id) const;
    s_UnitInfo& getUnitInfo(unitTypeID i) const;

private:
    std::string m_rulesDirectory = ".";
    std::unique_ptr<cParticleInfos> m_particleInfos;
    std::unique_ptr<cStructureInfos> m_structureInfos;
    std::unique_ptr<cBulletInfos> m_bulletInfos;
    std::unique_ptr<cSpecialInfos> m_specialInfos;
    std::unique_ptr<cUpgradeInfos> m_upgradeInfos;
    std::unique_ptr<cUnitInfos> m_unitInfos;
    std::unique_ptr<s_TerrainInfo> m_terrainInfo;
    std::map<std::pair<houseID, TechTreeKind>, std::unique_ptr<TechTree>> m_techTrees;
    // AI tuning values (AI.ini), the hard-coded defaults until installInfos() loads them
    brains::s_AiParameters m_aiParameters;
    brains::AIRuleSet m_emptyRules{};
    std::map<houseID, brains::AIRuleSet> m_campaignRules{};
    brains::AIRuleSet m_skirmishRules{};
    std::map<houseID, brains::AIRuleSet> m_skirmishBrainRules{};
    brains::AIRuleSet m_sandwormRules;
};