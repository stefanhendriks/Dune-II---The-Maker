#include <catch2/catch_test_macros.hpp>
#include "context/AIRulesLoader.hpp"
#include "gameobjects/players/HouseID.hpp"
#include "gameobjects/players/brains/AIRuleRunner.hpp"
#include "utils/IniParsing.hpp"
#include "utils/techtree/TechTree.hpp"
#include "utils/techtree/TechTreeLoader.hpp"

#include <algorithm>
#include <map>
#include <filesystem>
#include <format>
#include <limits>
#include <fstream>
#include <set>
#include <utility>

using brains::CellId;
using brains::UnitId;

namespace {

struct FakeBlackboard : brains::AIBlackboard {
    std::vector<UnitId> worms;
    std::set<UnitId> busy;
    std::set<UnitId> waiting;
    std::optional<CellId> cell;
    mutable int cellRequests = 0;
    bool readyToHunt = false;
    std::optional<UnitId> prey;
    mutable int preyRange = 0;
    int desired = 0;
    std::optional<CellId> spawnCell;
    const std::vector<CellId> *created = nullptr; // of the commander, to count new worms
    int randomResult = 0;
    int credits = 0;
    int power = 0;
    int spice = 0;
    mutable int spiceRadius = 0;
    int idleHarvesters = 0;
    int army = 0;
    int idleArmy = 0;
    int time = 0;
    int mission = 0;
    int storage = 0;
    std::map<structureID, int> structures;
    std::map<unitTypeID, int> units;
    std::set<structureID> beingBuilt;
    std::set<unitTypeID> beingTrained;
    bool yardIdle = false;
    std::set<structureID> idleFactories;
    std::set<structureID> affordableStructures;
    std::set<unitTypeID> affordableUnits;
    std::set<structureID> buildableStructures;
    std::set<unitTypeID> buildableUnits;
    std::set<structureID> upgradeStructures;
    std::set<unitTypeID> upgradeUnits;
    std::set<upgradeTypeID> offeredUpgrades;
    std::set<upgradeTypeID> appliedUpgrades;
    std::set<upgradeTypeID> runningUpgrades;
    std::set<brains::SpecialType> availableSpecials;
    std::set<brains::SpecialType> readySpecials;
    std::map<structureID, int> lost;
    bool awaitingPlacement = false;
    bool placementBlocked = false;
    bool enemyDetected = false;
    bool enemyBaseFound = false;
    std::map<brains::SquadId, int> squadSizes;
    std::map<unitTypeID, int> idleUnits;
    std::map<unitTypeID, int> unassignedUnits;
    std::map<std::pair<brains::SquadId, unitTypeID>, int> squadUnits;
    std::set<brains::SquadId> squadTargets;
    std::set<brains::SquadId> arrived;
    bool starportOpen = false;
    std::map<unitTypeID, brains::BuildQueue> unitQueues; // a unit that is not in it has the GENERAL queue
    std::set<brains::BuildQueue> busyQueues; // busy or missing: not idle
    mutable int randomBelow = 0; // the number randomNumberBelow() was last asked for

    bool starportAcceptsOrders() const override { return starportOpen; }
    int structureCount(structureID type) const override { return structures.contains(type) ? structures.at(type) : 0; }
    int unitCount(unitTypeID type) const override { return units.contains(type) ? units.at(type) : 0; }
    bool isBuildingStructure(structureID type) const override { return beingBuilt.contains(type); }
    bool isTrainingUnit(unitTypeID type) const override { return beingTrained.contains(type); }
    bool isConstructionYardIdle() const override { return yardIdle; }
    bool isFactoryIdle(structureID factory) const override { return idleFactories.contains(factory); }
    std::map<unitTypeID, int> buildTimes;
    int buildTimeTicks(unitTypeID type) const override { return buildTimes.contains(type) ? buildTimes.at(type) : 0; }
    std::map<structureID, int> drains;
    int powerDrain(structureID type) const override { return drains.contains(type) ? drains.at(type) : 0; }
    brains::BuildQueue queueOf(unitTypeID type) const override { return unitQueues.contains(type) ? unitQueues.at(type) : brains::BuildQueue::GENERAL; }
    bool isQueueIdle(brains::BuildQueue queue) const override { return !busyQueues.contains(queue); }
    int lostStructureCount(structureID type) const override { return lost.contains(type) ? lost.at(type) : 0; }
    bool hasLostStructure() const override { return std::ranges::any_of(lost, [](const auto &entry) { return entry.second > 0; }); }
    structureID awaitingType = structureID::WINDTRAP;
    bool isStructureAwaitingPlacement(structureID type) const override { return awaitingPlacement && awaitingType == type; }
    bool isPlacementBlocked() const override { return placementBlocked; }
    bool isEnemyDetected() const override { return enemyDetected; }
    bool isEnemyBaseFound() const override { return enemyBaseFound; }
    int squadSize(brains::SquadId squad) const override { return squadSizes.contains(squad) ? squadSizes.at(squad) : 0; }
    int squadUnitCount(brains::SquadId squad, unitTypeID type) const override { return squadUnits.contains({squad, type}) ? squadUnits.at({squad, type}) : 0; }
    int unassignedUnitCount(unitTypeID type) const override { return unassignedUnits.contains(type) ? unassignedUnits.at(type) : 0; }
    int idleUnitCount(unitTypeID type) const override { return idleUnits.contains(type) ? idleUnits.at(type) : 0; }
    bool squadHasTarget(brains::SquadId squad) const override { return squadTargets.contains(squad); }
    bool squadArrived(brains::SquadId squad) const override { return arrived.contains(squad); }
    bool canAfford(structureID type) const override { return affordableStructures.contains(type); }
    bool canAfford(unitTypeID type) const override { return affordableUnits.contains(type); }
    bool canBuild(structureID type) const override { return buildableStructures.contains(type); }
    bool canBuild(unitTypeID type) const override { return buildableUnits.contains(type); }
    bool isUpgradeAvailable(structureID type) const override { return upgradeStructures.contains(type); }
    bool isUpgradeAvailable(unitTypeID type) const override { return upgradeUnits.contains(type); }
    bool isUpgradeAvailable(upgradeTypeID type) const override { return offeredUpgrades.contains(type); }
    bool isUpgradeApplied(upgradeTypeID type) const override { return appliedUpgrades.contains(type); }
    bool isUpgrading(upgradeTypeID type) const override { return runningUpgrades.contains(type); }
    bool isSpecialAvailable(brains::SpecialType special) const override { return availableSpecials.contains(special); }
    bool isSpecialReady(brains::SpecialType special) const override { return readySpecials.contains(special); }

    std::vector<UnitId> mySandworms() const override { return worms; }
    bool isIdle(UnitId unit) const override { return !busy.contains(unit); }
    bool isWaiting(UnitId unit) const override { return waiting.contains(unit); }
    std::optional<CellId> randomSandwormCell() const override
    {
        cellRequests++;
        return cell;
    }
    bool isReadyToHunt(UnitId) const override { return readyToHunt; }
    std::optional<UnitId> nearestPreyWithin(UnitId, int cells) const override
    {
        preyRange = cells;
        return prey;
    }
    int sandwormCount() const override
    {
        const std::size_t newWorms = created ? created->size() : 0;
        return static_cast<int>(worms.size() + newWorms);
    }
    int desiredSandworms() const override { return desired; }
    std::optional<CellId> randomSandwormSpawnCell() const override { return spawnCell; }
    bool highestRolls = false;
    int randomNumberBelow(int number) const override
    {
        randomBelow = number;
        return highestRolls ? number - 1 : randomResult;
    }
    int reserved = 0;
    int reservedMoney() const override { return reserved; }
    int money() const override { return credits; }
    int powerBalance() const override { return power; }
    int spiceCellsNearRefineries(int cells) const override
    {
        spiceRadius = cells;
        return spice;
    }
    int idleHarvesterCount() const override { return idleHarvesters; }
    int armySize() const override { return army; }
    int idleArmyCount() const override { return idleArmy; }
    int gameTime() const override { return time; }
    int missionLevel() const override { return mission; }
    int spiceCapacityRatio() const override { return storage; }
};

struct FakeCommander : brains::AICommander {
    std::vector<std::pair<UnitId, CellId>> moved;
    std::vector<UnitId> died;
    std::vector<CellId> created;
    std::vector<UnitId> attacked;
    int huntsEnded = 0;

    void moveTo(UnitId unit, CellId cell) override { moved.emplace_back(unit, cell); }
    void die(UnitId unit) override { died.push_back(unit); }
    void attack(UnitId, UnitId target) override { attacked.push_back(target); }
    void endHunt(UnitId) override { huntsEnded++; }
    void createSandworm(CellId cell) override { created.push_back(cell); }
    bool trainUnit(unitTypeID type) override
    {
        if (!canDo || cannotTrain.contains(type)) return false;
        trained.push_back(type);
        return true;
    }
    bool buildStructure(structureID type) override
    {
        if (!canBuild || cannotBuild.contains(type)) return false;
        built.push_back(type);
        return true;
    }
    bool placeStructure() override
    {
        if (!canDo) return false;
        placed++;
        return true;
    }
    std::vector<structureID> placedNew;
    bool placeNewStructure(structureID type) override
    {
        if (!canDo) return false;
        placedNew.push_back(type);
        return true;
    }
    int cancelled = 0;
    bool cancelStructure() override
    {
        if (!canDo) return false;
        cancelled++;
        return true;
    }

    bool assignUnit(brains::SquadId squad, unitTypeID type) override
    {
        if (!canDo) return false;
        assigned.emplace_back(squad, type);
        return true;
    }
    bool releaseSquad(brains::SquadId squad) override
    {
        released.push_back(squad);
        return true;
    }
    bool selectSquadTarget(brains::SquadId squad, brains::SquadTarget target) override
    {
        selected.push_back(squad);
        targets.push_back(target);
        return true;
    }
    bool moveSquad(brains::SquadId squad) override
    {
        if (!canDo) return false;
        moved_squads.push_back(squad);
        return true;
    }
    bool orderFromStarport(unitTypeID type) override
    {
        if (!starportOffers.contains(type)) return false;
        ordered.push_back(type);
        return true;
    }

    bool startUpgrade(upgradeTypeID type) override
    {
        if (!upgradesOffered.contains(type)) return false;
        upgradesStarted.push_back(type);
        return true;
    }

    bool launchSpecial(brains::SpecialType special, const brains::SpecialDestination &destination) override
    {
        if (!specialsWaiting.contains(special)) return false;
        launched.emplace_back(special, destination);
        return true;
    }

    std::map<std::string, brains::AIRuleSet> files; // what loadRules() can read, by file name
    std::vector<std::string> filesAsked;
    std::optional<brains::AIRuleSet> loadRules(const std::string &filename) override
    {
        filesAsked.push_back(filename);
        const auto found = files.find(filename);
        if (found == files.end()) return std::nullopt;
        return found->second;
    }

    bool scout(std::optional<unitTypeID> type) override
    {
        scoutCalls++;
        scoutedWith.push_back(type);
        return canScout;
    }

    void reserveMoney(int amount) override { reservedAmounts.push_back(amount); }
    void reserveMoney(const brains::BuildItem &item) override { reservedItems.push_back(item); }
    bool repairStructures(int belowPercent) override { repairs.push_back(belowPercent); return true; }
    bool recallDamagedUnits(int belowPercent, std::optional<brains::SquadId> squad,
                            std::optional<int> belowPercentNearFight) override
    {
        recalls.emplace_back(belowPercent, squad);
        recallsNearFight.push_back(belowPercentNearFight);
        return true;
    }
    bool sendToThreat(CellId cell, int count, std::optional<brains::SquadId> squad) override
    {
        threats.emplace_back(cell, count, squad);
        return true;
    }

    std::vector<int> repairs;
    std::vector<int> repairRates;
    void setRepairRate(int percent) override { repairRates.push_back(percent); }
    std::vector<CellId> ejections;
    bool ejectRepairingUnits(CellId cell) override { ejections.push_back(cell); return true; }
    std::vector<std::pair<int, std::optional<brains::SquadId>>> recalls;
    std::vector<std::optional<int>> recallsNearFight;
    std::vector<std::tuple<CellId, int, std::optional<brains::SquadId>>> threats;

    std::vector<int> reservedAmounts;
    std::vector<brains::BuildItem> reservedItems;
    bool canScout = false; // whether scout() gives an order
    int scoutCalls = 0;
    std::vector<std::optional<unitTypeID>> scoutedWith;
    std::set<brains::SpecialType> specialsWaiting; // what launchSpecial() can fire
    std::vector<std::pair<brains::SpecialType, brains::SpecialDestination>> launched;
    std::set<upgradeTypeID> upgradesOffered; // what startUpgrade() can start
    std::vector<upgradeTypeID> upgradesStarted;
    std::set<unitTypeID> starportOffers; // what orderFromStarport() can order
    std::vector<unitTypeID> ordered;

    std::vector<std::pair<brains::SquadId, unitTypeID>> assigned;
    std::vector<brains::SquadId> released;
    std::vector<brains::SquadId> selected;
    std::vector<brains::SquadTarget> targets;
    std::vector<brains::SquadId> moved_squads;

    bool canDo = true;    // false: train_unit() and place_structure() do nothing
    bool canBuild = true; // false: build_structure() does nothing
    std::set<structureID> cannotBuild; // build_structure() does nothing for these
    std::set<unitTypeID> cannotTrain; // train_unit() does nothing for these

    std::vector<unitTypeID> trained;
    std::vector<structureID> built;
    int placed = 0;
};

brains::AIRuleSet loadedShippedRules(const std::string &filename)
{
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    REQUIRE(AIRulesLoader().load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/brn/" + filename, rules, errors));
    return rules;
}

// The tests of the shipped rules are about what the rules decide, tick by tick. The pacing of the files (the COOLDOWN 10 and the
// THROTTLE 5 or 2 of the rules that were checked every tick) is taken away here, see "Shipped rules - ... THROTTLE".
brains::AIRuleSet shippedRules(const std::string &filename = "SandwormRules.brn")
{
    brains::AIRuleSet rules = loadedShippedRules(filename);
    for (brains::AIRule &rule : rules.rules) {
        if (!rule.isGameRule()) continue;
        if (rule.cooldown == brains::BrainTicks{10} && rule.maxCooldown == brains::BrainTicks{10}) {
            rule.cooldown = rule.maxCooldown = brains::BrainTicks{0};
        }
        rule.throttle = brains::BrainTicks{0};
    }
    return rules;
}

// the name in CampaignRules<name>.brn
std::string campaignHouseName(houseID house)
{
    switch (house) {
        case houseID::HARKONNEN: return "Harkonnen";
        case houseID::ORDOS: return "Ordos";
        case houseID::SARDAUKAR: return "Sardaukar";
        default: return "Atreides";
    }
}

// the campaign rules of a house, after their first tick: that loads the common rules
brains::AIRuleRunner campaignRunner(houseID house = houseID::ATREIDES)
{
    brains::AIRuleRunner runner(shippedRules("CampaignRules" + campaignHouseName(house) + ".brn"));
    FakeCommander commander;
    commander.files["CampaignRulesCommon.brn"] = shippedRules("CampaignRulesCommon.brn");
    FakeBlackboard blackboard;
    brains::ScriptMemory memory;
    runner.think(blackboard, memory, commander, false);
    REQUIRE(commander.filesAsked == std::vector<std::string>{"CampaignRulesCommon.brn"});
    return runner;
}

void tick(brains::AIRuleRunner &runner, const FakeBlackboard &blackboard, FakeCommander &commander, int times, bool controlsWorms = true,
          brains::ScriptMemory *memory = nullptr)
{
    brains::ScriptMemory ownMemory;
    for (int i = 0; i < times; i++) {
        runner.think(blackboard, memory ? *memory : ownMemory, commander, controlsWorms);
    }
}

}

TEST_CASE("Shipped sandworm rules - every 5 ticks, idle worms that are not waiting get a cell", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}, UnitId{2}, UnitId{3}};
    blackboard.busy = {UnitId{1}};
    blackboard.waiting = {UnitId{2}};
    blackboard.cell = CellId{42};
    FakeCommander commander;
    brains::AIRuleRunner runner(shippedRules());

    tick(runner, blackboard, commander, 4);
    REQUIRE(commander.moved.empty());

    tick(runner, blackboard, commander, 1);
    REQUIRE(blackboard.cellRequests == 1);
    REQUIRE(commander.moved == std::vector<std::pair<UnitId, CellId>>{{UnitId{3}, CellId{42}}});
    REQUIRE(commander.died.empty());

    tick(runner, blackboard, commander, 5);
    REQUIRE(commander.moved.size() == 2);
}

TEST_CASE("Shipped sandworm rules - a worm dies when no cell is found", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    FakeCommander commander;
    brains::AIRuleRunner runner(shippedRules());

    tick(runner, blackboard, commander, 5);

    REQUIRE(blackboard.cellRequests == 1);
    REQUIRE(commander.moved.empty());
    REQUIRE(commander.died == std::vector<UnitId>{UnitId{1}});
}

TEST_CASE("Sandworm rules - a worm gets only the matching rule with the highest priority", "[ai][sandworm]")
{
    using brains::AIRule;
    using brains::RuleAction;
    using brains::RuleCondition;
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}, UnitId{2}};
    blackboard.busy = {UnitId{2}};
    blackboard.cell = CellId{42};
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {
        AIRule{.name = "low", .when = {}, .action = RuleAction::DIE, .priority = brains::RulePriority{1}, .cooldown = brains::BrainTicks{1}},
        AIRule{.name = "high", .when = {{RuleCondition::IDLE}}, .action = RuleAction::MOVE_TO_RANDOM_CELL, .priority = brains::RulePriority{2}, .cooldown = brains::BrainTicks{1}},
    }});

    tick(runner, blackboard, commander, 1);

    REQUIRE(commander.moved == std::vector<std::pair<UnitId, CellId>>{{UnitId{1}, CellId{42}}});
    REQUIRE(commander.died == std::vector<UnitId>{UnitId{2}});
}

TEST_CASE("Shipped sandworm rules - missing worms come back at once, then after a random wait of 60 to 240 seconds", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.desired = 3;
    blackboard.spawnCell = CellId{7};
    blackboard.randomResult = 100;
    FakeCommander commander;
    blackboard.created = &commander.created;
    brains::AIRuleRunner runner(shippedRules());

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.created.size() == 2); // at most two per action

    tick(runner, blackboard, commander, 700); // the wait after the action
    REQUIRE(commander.created.size() == 2);

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.created.size() == 3);

    tick(runner, blackboard, commander, 5000);
    REQUIRE(commander.created.size() == 3);
}

TEST_CASE("Sandworm rules - without control of the worms they are still created", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.cell = CellId{42};
    blackboard.desired = 2;
    blackboard.spawnCell = CellId{7};
    FakeCommander commander;
    blackboard.created = &commander.created;
    brains::AIRuleRunner runner(shippedRules());

    tick(runner, blackboard, commander, 600, false);

    REQUIRE(commander.moved.empty());
    REQUIRE(commander.created == std::vector<CellId>{CellId{7}});
}

TEST_CASE("Shipped sandworm rules - a worm ready to hunt attacks a unit within 16 cells instead of wandering", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.cell = CellId{42};
    blackboard.readyToHunt = true;
    blackboard.prey = UnitId{9};
    FakeCommander commander;
    brains::AIRuleRunner runner(shippedRules());

    tick(runner, blackboard, commander, 1);

    REQUIRE(commander.attacked == std::vector<UnitId>{UnitId{9}});
    REQUIRE(blackboard.preyRange == 16);
    REQUIRE(commander.huntsEnded == 1);
    REQUIRE(commander.moved.empty());
}

TEST_CASE("Shipped sandworm rules - without prey the hunt is over and the worm wanders", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.cell = CellId{42};
    blackboard.readyToHunt = true;
    FakeCommander commander;
    brains::AIRuleRunner runner(shippedRules());

    tick(runner, blackboard, commander, 5);

    REQUIRE(commander.attacked.empty());
    REQUIRE(commander.huntsEnded == 5);
    REQUIRE(commander.moved.size() == 1);
}

namespace {

brains::AIRuleSet rulesFrom(const std::string &contents)
{
    const auto path = std::filesystem::temp_directory_path() / "d2tm_test_runner_rules.brn";
    std::ofstream(path) << "[Meta]\nname = test\n" << contents;
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    const bool loaded = AIRulesLoader().load(path.string(), rules, errors);
    std::filesystem::remove(path);
    INFO((errors.empty() ? std::string() : errors.front()));
    REQUIRE(loaded);
    return rules;
}

}

TEST_CASE("Sandworm rules - a rule sets a variable that another rule reads", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\npanic_mode = FALSE\n"
        "[Rule: Panic]\nWHEN worm_count() < 2\nDO SET panic_mode TO TRUE\nPRIORITY 2\nCOOLDOWN 3\n"
        "[Rule: Flee]\nWHEN idle() AND panic_mode IS TRUE\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"));

    tick(runner, blackboard, commander, 1, true, &memory);
    REQUIRE(memory.getVar("panic_mode") == brains::ScriptValue{1});
    REQUIRE(commander.died.size() == 1);
}

TEST_CASE("Sandworm rules - a rule can change how many worms are desired", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.desired = 1;
    blackboard.spawnCell = CellId{7};
    FakeCommander commander;
    blackboard.created = &commander.created;
    brains::AIRuleSet rules = shippedRules();
    const brains::AIRuleSet more = rulesFrom(
        "[StateVariables]\ndesired_worms = desired_worms()\n"
        "[Rule: More]\nWHEN desired_worms IS 1\nDO SET desired_worms TO 3\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: Extra]\nWHEN worm_count() < desired_worms\nDO create_worm()\nPRIORITY 1\nCOOLDOWN 600\n");
    rules.rules = more.rules; // instead of the shipped Respawn
    rules.stateVariables = more.stateVariables;
    brains::AIRuleRunner runner(rules);

    tick(runner, blackboard, commander, 1200);

    REQUIRE(commander.created.size() == 3);
}

TEST_CASE("Sandworm rules - NOT turns around the one condition after it", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}, UnitId{2}, UnitId{3}};
    blackboard.busy = {UnitId{2}};
    blackboard.waiting = {UnitId{3}};
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\npanic_mode = FALSE\n"
        "[Rule: r]\nWHEN NOT waiting() AND idle() AND NOT panic_mode IS TRUE\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"
        "[Rule: s]\nWHEN worm_count() < 0\nDO SET panic_mode TO TRUE\nPRIORITY 1\nCOOLDOWN 1\n"));

    tick(runner, blackboard, commander, 1);

    REQUIRE(commander.died == std::vector<UnitId>{UnitId{1}});
}

TEST_CASE("Sandworm rules - parentheses group conditions and can be nested", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}, UnitId{2}, UnitId{3}};
    blackboard.busy = {UnitId{2}, UnitId{3}};
    blackboard.waiting = {UnitId{1}, UnitId{3}};
    FakeCommander commander;

    const auto diedWith = [&](const std::string &when) {
        commander.died.clear();
        brains::AIRuleRunner runner(rulesFrom("[Rule: r]\nWHEN " + when + "\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"));
        tick(runner, blackboard, commander, 1);
        return commander.died;
    };

    // worm 1: waiting and idle, worm 2: busy and not waiting, worm 3: waiting and busy
    CHECK(diedWith("NOT waiting() AND idle()").empty());
    CHECK(diedWith("(NOT waiting()) AND idle()").empty());
    CHECK(diedWith("NOT (waiting() AND idle())") == std::vector<UnitId>{UnitId{2}, UnitId{3}});
    CHECK(diedWith("NOT(NOT (waiting() AND (idle())))") == std::vector<UnitId>{UnitId{1}});
    CHECK(diedWith("(worm_count() < 4 AND (NOT idle( ))) AND waiting()") == std::vector<UnitId>{UnitId{3}});
}

TEST_CASE("Sandworm rules - OR holds when one side holds and binds weaker than AND", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}, UnitId{2}, UnitId{3}, UnitId{4}};
    blackboard.busy = {UnitId{2}, UnitId{4}};
    blackboard.waiting = {UnitId{3}, UnitId{4}};
    FakeCommander commander;

    const auto diedWith = [&](const std::string &when) {
        commander.died.clear();
        brains::AIRuleRunner runner(rulesFrom("[Rule: r]\nWHEN " + when + "\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"));
        tick(runner, blackboard, commander, 1);
        return commander.died;
    };

    // worm 1: idle, worm 2: busy, worm 3: idle and waiting, worm 4: busy and waiting
    CHECK(diedWith("idle() OR waiting()") == std::vector<UnitId>{UnitId{1}, UnitId{3}, UnitId{4}});
    CHECK(diedWith("waiting() OR idle() AND NOT waiting()") == std::vector<UnitId>{UnitId{1}, UnitId{3}, UnitId{4}});
    CHECK(diedWith("idle() AND waiting() OR NOT idle()") == std::vector<UnitId>{UnitId{2}, UnitId{3}, UnitId{4}});
    CHECK(diedWith("(idle() OR waiting()) AND NOT idle()") == std::vector<UnitId>{UnitId{4}});
    CHECK(diedWith("NOT (idle() OR waiting())") == std::vector<UnitId>{UnitId{2}});
    CHECK(diedWith("worm_count() < 1 OR worm_count() < 5 AND waiting()") == std::vector<UnitId>{UnitId{3}, UnitId{4}});
}

TEST_CASE("Sandworm rules - a yes/no function is TRUE or FALSE in a comparison", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}, UnitId{2}, UnitId{3}};
    blackboard.busy = {UnitId{2}, UnitId{3}};
    blackboard.waiting = {UnitId{1}, UnitId{3}};
    FakeCommander commander;

    const auto diedWith = [&](const std::string &when) {
        commander.died.clear();
        brains::AIRuleRunner runner(rulesFrom(
            "[StateVariables]\nflag = FALSE\n"
            "[Rule: r]\nWHEN " + when + "\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"));
        tick(runner, blackboard, commander, 1);
        return commander.died;
    };

    // worm 1: waiting and idle, worm 2: busy and not waiting, worm 3: waiting and busy
    CHECK(diedWith("idle() IS TRUE") == diedWith("idle()"));
    CHECK(diedWith("idle() IS FALSE") == diedWith("NOT idle()"));
    CHECK(diedWith("idle() IS FALSE") == std::vector<UnitId>{UnitId{2}, UnitId{3}});
    CHECK(diedWith("idle() IS waiting()") == std::vector<UnitId>{UnitId{1}, UnitId{2}});
    CHECK(diedWith("idle() IS flag") == std::vector<UnitId>{UnitId{2}, UnitId{3}});
}

TEST_CASE("Sandworm rules - hunting works with functions written as comparisons", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.readyToHunt = true;
    blackboard.prey = UnitId{9};
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: r]\nWHEN ready_to_hunt() IS TRUE AND unit_within(7) IS TRUE\nDO attack_unit()\nPRIORITY 1\nCOOLDOWN 1\n"));

    tick(runner, blackboard, commander, 1);

    REQUIRE(commander.attacked == std::vector<UnitId>{UnitId{9}});
    REQUIRE(blackboard.preyRange == 7);
    REQUIRE(commander.huntsEnded == 1);
}

TEST_CASE("Sandworm rules - variables start with the value of [StateVariables]", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\neat_count = 3\n"
        "[Rule: r]\nWHEN eat_count IS 3\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"));

    tick(runner, blackboard, commander, 1);

    REQUIRE(commander.died == std::vector<UnitId>{UnitId{1}});
}

TEST_CASE("Sandworm rules - SET takes the result of a function", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.desired = 4;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nat_start = worm_count()\nwanted = 0\nresting = FALSE\n"
        "[Rule: a]\nWHEN wanted IS 0\nDO SET wanted TO desired_worms()\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: b]\nWHEN resting IS FALSE\nDO SET resting TO idle()\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1, true, &memory);

    REQUIRE(memory.getVar("at_start") == brains::ScriptValue{1});
    REQUIRE(memory.getVar("wanted") == brains::ScriptValue{4});
    REQUIRE(memory.getVar("resting") == brains::ScriptValue{blackboard.isIdle(UnitId{1}) ? 1 : 0});
}

TEST_CASE("Shipped empty rules - no rules, runs without seeing or doing anything", "[ai]")
{
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    REQUIRE(AIRulesLoader().load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/brn/EmptyRules.brn", rules, errors));
    REQUIRE(rules.rules.empty());

    brains::AIBlackboard blackboard;
    brains::AICommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rules);

    runner.think(blackboard, memory, commander, true);
}

namespace {
struct AlarmBlackboard : FakeBlackboard {
    int ticksLeft = 0;
    int alarmTicksLeft(std::string_view alarm) const override { return alarm == "base_attacked" ? ticksLeft : 0; }
    int ticksSince = 1000000;
    int alarmTicksSince(std::string_view alarm) const override { return alarm == "base_attacked" ? ticksSince : 1000000; }
};
}

TEST_CASE("AI rules - a rule reads the timer of an alarm and cuts the alarm short", "[ai][player]")
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "d2tm_test_alarm_rules.brn";
    std::ofstream(path) << "[Meta]\n" << "name = \"Player\"\n"
                        << "[StateVariables]\n" << "base_attacked = FALSE\n" << "age = 0\n"
                        << "[Rule: Age]\n" << "WHEN base_attacked IS 1\n" << "DO SET age TO 300 - alarm_ticks_left(base_attacked)\n"
                        << "PRIORITY 2\n" << "COOLDOWN 0\n"
                        << "[Rule: Cut]\n" << "WHEN base_attacked IS 1 AND alarm_ticks_left(base_attacked) < 250\n" << "DO SET base_attacked TO FALSE\n"
                        << "PRIORITY 1\n" << "COOLDOWN 0\n";
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    const bool loaded = AIRulesLoader().load(path.string(), rules, errors);
    std::filesystem::remove(path);
    REQUIRE(errors == std::vector<std::string>{});
    REQUIRE(loaded);

    AlarmBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rules);
    memory.setVar("base_attacked", brains::ScriptValue{1});

    blackboard.ticksLeft = 280;
    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(memory.getVar("age") == brains::ScriptValue{20});
    CHECK(memory.getVar("base_attacked") == brains::ScriptValue{1});

    blackboard.ticksLeft = 200;
    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(memory.getVar("age") == brains::ScriptValue{100});
    CHECK(memory.getVar("base_attacked") == brains::ScriptValue{0});
}

TEST_CASE("AI rules - a rule reacts to an alarm that was raised recently, also after it was cleared", "[ai][player]")
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "d2tm_test_alarm_since_rules.brn";
    std::ofstream(path) << "[Meta]\n" << "name = \"Player\"\n"
                        << "[StateVariables]\n" << "base_attacked = FALSE\n" << "recent = FALSE\n"
                        << "[Rule: Recent]\n" << "WHEN alarm_ticks_since(base_attacked) < 50\n" << "DO SET recent TO TRUE\n"
                        << "PRIORITY 1\n" << "COOLDOWN 0\n";
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    const bool loaded = AIRulesLoader().load(path.string(), rules, errors);
    std::filesystem::remove(path);
    REQUIRE(errors == std::vector<std::string>{});
    REQUIRE(loaded);

    AlarmBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rules);

    tick(runner, blackboard, commander, 1, true, &memory); // never raised
    CHECK(memory.getVar("recent") == brains::ScriptValue{0});

    blackboard.ticksSince = 49; // the alarm itself is off (cleared)
    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(memory.getVar("base_attacked") == brains::ScriptValue{0});
    CHECK(memory.getVar("recent") == brains::ScriptValue{1});
}

TEST_CASE("AI rules - the functions about the player can be compared and stored", "[ai][player]")
{
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "d2tm_test_player_rules.brn";
    std::ofstream(path) << "[Meta]\n" << "name = \"Player\"\n"
                        << "[StateVariables]\n" << "start_money = money()\n" << "start_spice = spice_within_radius(3)\n"
                        << "full = 0\n" << "credits = 0\n" << "spice = 0\n" << "short_of_power = FALSE\n" << "stuck = 0\n"
                        << "[Rule: Money]\n" << "WHEN 999 < money()\n" << "DO SET credits TO money()\n"
                        << "PRIORITY 1\n" << "COOLDOWN 0\n"
                        << "[Rule: Storage]\n" << "WHEN 85 < spice_capacity_ratio()\n" << "DO SET full TO spice_capacity_ratio()\n"
                        << "PRIORITY 1\n" << "COOLDOWN 0\n"
                        << "[Rule: Power]\n" << "WHEN power_balance() < -5\n" << "DO SET short_of_power TO TRUE\n"
                        << "PRIORITY 1\n" << "COOLDOWN 0\n"
                        << "[Rule: Spice]\n" << "WHEN spice_within_radius(12) < 20\n" << "DO SET spice TO spice_within_radius(12)\n"
                        << "PRIORITY 1\n" << "COOLDOWN 0\n"
                        << "[Rule: Harvesters]\n" << "WHEN 0 < idle_harvester_count()\n" << "DO SET stuck TO idle_harvester_count()\n"
                        << "PRIORITY 1\n" << "COOLDOWN 0\n";
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    const bool loaded = AIRulesLoader().load(path.string(), rules, errors);
    std::filesystem::remove(path);
    REQUIRE(errors == std::vector<std::string>{});
    REQUIRE(loaded);

    FakeBlackboard blackboard;
    blackboard.credits = 1500;
    blackboard.power = -10;
    blackboard.spice = 7;
    blackboard.idleHarvesters = 2;
    blackboard.storage = 90;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rules);

    tick(runner, blackboard, commander, 1, true, &memory);

    REQUIRE(memory.getVar("start_money") == brains::ScriptValue{1500});
    REQUIRE(memory.getVar("start_spice") == brains::ScriptValue{7});
    REQUIRE(memory.getVar("credits") == brains::ScriptValue{1500});
    REQUIRE(memory.getVar("short_of_power") == brains::ScriptValue{1});
    REQUIRE(memory.getVar("spice") == brains::ScriptValue{7});
    REQUIRE(blackboard.spiceRadius == 12);
    REQUIRE(memory.getVar("stuck") == brains::ScriptValue{2});
    REQUIRE(memory.getVar("full") == brains::ScriptValue{90});
}

TEST_CASE("AI rules - the functions about buildings and units", "[ai]")
{
    using brains::PlayerSensor;
    using brains::PlayerValue;
    FakeBlackboard blackboard;
    blackboard.structures = {{structureID::REFINERY, 2}};
    blackboard.units = {{unitTypeID::TRIKE, 3}};
    blackboard.beingBuilt = {structureID::WINDTRAP};
    blackboard.beingTrained = {unitTypeID::TRIKE};
    blackboard.yardIdle = true;
    blackboard.idleFactories = {structureID::WOR};
    blackboard.affordableStructures = {structureID::SILO};
    blackboard.affordableUnits = {unitTypeID::QUAD};
    blackboard.buildableStructures = {structureID::RADAR};
    blackboard.buildableUnits = {unitTypeID::TANK};
    blackboard.upgradeStructures = {structureID::TURRET};
    blackboard.army = 12;
    blackboard.idleArmy = 5;
    blackboard.upgradeUnits = {unitTypeID::LAUNCHER};
    blackboard.availableSpecials = {brains::SpecialType::DEATHHAND, brains::SpecialType::FREMEN};
    blackboard.readySpecials = {brains::SpecialType::DEATHHAND};
    blackboard.time = 4200;
    blackboard.mission = 7;
    blackboard.lost = {{structureID::WINDTRAP, 2}};
    blackboard.drains = {{structureID::PALACE, 80}};
    blackboard.awaitingPlacement = true;

    blackboard.buildTimes = {{unitTypeID::TANK, 100}};
    const std::vector<std::pair<PlayerValue, int>> expected = {
        {{PlayerSensor::COUNT_BUILDING, structureID::REFINERY}, 2},
        {{PlayerSensor::COUNT_UNIT, unitTypeID::TRIKE}, 3},
        {{PlayerSensor::MISSION_LEVEL}, 7},
        {{PlayerSensor::SQUAD_UNIT_COUNT, brains::SquadUnit{brains::SquadId{2}, unitTypeID::TANK}}, 0},
        {{PlayerSensor::IS_BUILDING_STRUCTURE, structureID::WINDTRAP}, 1},
        {{PlayerSensor::IS_TRAINING_UNIT, unitTypeID::TRIKE}, 1},
        {{PlayerSensor::CONSTRUCTION_YARD_IDLE}, 1},
        {{PlayerSensor::FACTORY_IDLE, structureID::WOR}, 1},
        {{PlayerSensor::FACTORY_IDLE, structureID::BARRACKS}, 0},
        {{PlayerSensor::CAN_AFFORD_ENTITY, structureID::SILO}, 1},
        {{PlayerSensor::CAN_AFFORD_ENTITY, unitTypeID::QUAD}, 1},
        {{PlayerSensor::CAN_BUILD_ENTITY, structureID::RADAR}, 1},
        {{PlayerSensor::CAN_BUILD_ENTITY, structureID::SILO}, 0},
        {{PlayerSensor::CAN_BUILD_ENTITY, unitTypeID::TANK}, 1},
        {{PlayerSensor::CAN_BUILD_ENTITY, unitTypeID::QUAD}, 0},
        {{PlayerSensor::BUILD_TIME, brains::UnitPercent{unitTypeID::TANK, 125}}, 125},
        {{PlayerSensor::UPGRADE_AVAILABLE, structureID::TURRET}, 1},
        {{PlayerSensor::UPGRADE_AVAILABLE, structureID::RADAR}, 0},
        {{PlayerSensor::UPGRADE_AVAILABLE, unitTypeID::LAUNCHER}, 1},
        {{PlayerSensor::UPGRADE_AVAILABLE, unitTypeID::TANK}, 0},
        {{PlayerSensor::SPECIAL_AVAILABLE, brains::SpecialType::DEATHHAND}, 1},
        {{PlayerSensor::SPECIAL_AVAILABLE, brains::SpecialType::SABOTEUR}, 0},
        {{PlayerSensor::SPECIAL_READY, brains::SpecialType::DEATHHAND}, 1},
        {{PlayerSensor::SPECIAL_READY, brains::SpecialType::FREMEN}, 0},
        {{PlayerSensor::ARMY_SIZE}, 12},
        {{PlayerSensor::IDLE_ARMY_COUNT}, 5},
        {{PlayerSensor::GAME_TIME}, 4200},
        {{PlayerSensor::LOST_STRUCTURE_COUNT, structureID::WINDTRAP}, 2},
        {{PlayerSensor::LOST_STRUCTURE_COUNT, structureID::SILO}, 0},
        {{PlayerSensor::POWER_DRAIN, structureID::PALACE}, 80},
        {{PlayerSensor::POWER_DRAIN, structureID::WINDTRAP}, 0},
        {{PlayerSensor::STRUCTURE_AWAITING_PLACEMENT, structureID::WINDTRAP}, 1},
        {{PlayerSensor::STRUCTURE_AWAITING_PLACEMENT, structureID::RADAR}, 0},
    };
    for (const auto &[function, value] : expected) {
        brains::AIRuleSet ruleSet;
        ruleSet.stateVariables = {{"result", function}};
        brains::AIRuleRunner runner(ruleSet);
        brains::ScriptMemory memory;
        FakeCommander commander;

        tick(runner, blackboard, commander, 1, false, &memory);

        CHECK(memory.getVar("result") == brains::ScriptValue{value});
    }
}

TEST_CASE("AI rules - setting a variable does not take the order of a worm", "[ai][sandworm]")
{
    using brains::AIRule;
    using brains::RuleAction;
    brains::AIRuleSet ruleSet;
    ruleSet.stateVariables = {{"seen", brains::ScriptValue{0}}};
    ruleSet.rules = {
        AIRule{.name = "note", .when = {{brains::RuleCondition::IDLE}}, .action = RuleAction::SET, .priority = brains::RulePriority{3},
               .cooldown = brains::BrainTicks{1}, .assignment = brains::Assignment{"seen", brains::ScriptValue{1}}},
        AIRule{.name = "move", .when = {}, .action = RuleAction::MOVE_TO_RANDOM_CELL, .priority = brains::RulePriority{2},
               .cooldown = brains::BrainTicks{1}},
        AIRule{.name = "die", .when = {}, .action = RuleAction::DIE, .priority = brains::RulePriority{1},
               .cooldown = brains::BrainTicks{1}},
    };
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.cell = CellId{42};
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(ruleSet);

    tick(runner, blackboard, commander, 1, true, &memory);

    CHECK(memory.getVar("seen") == brains::ScriptValue{1});
    CHECK(commander.moved.size() == 1);
    CHECK(commander.died.empty());
}

namespace {

brains::AIRule buildRule(brains::RuleAction action, int priority, std::vector<brains::Condition> when = {})
{
    brains::AIRule rule{.name = "build", .when = std::move(when), .action = action,
                        .priority = brains::RulePriority{priority}};
    rule.unit = unitTypeID::HARVESTER;
    rule.structure = structureID::REFINERY;
    return rule;
}

}

TEST_CASE("Build rules - train_unit() trains the unit once a tick while its conditions hold", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.affordableUnits = {unitTypeID::HARVESTER};
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {buildRule(
        brains::RuleAction::TRAIN_UNIT, 1,
        {brains::Condition{brains::Comparison{brains::PlayerValue{brains::PlayerSensor::CAN_AFFORD_ENTITY, unitTypeID::HARVESTER},
                                              brains::CompareOp::EQUAL, brains::ScriptValue{1}}}})}});

    tick(runner, blackboard, commander, 2);
    REQUIRE(commander.trained == std::vector<unitTypeID>{unitTypeID::HARVESTER, unitTypeID::HARVESTER});

    blackboard.affordableUnits.clear();
    tick(runner, blackboard, commander, 3);
    REQUIRE(commander.trained.size() == 2);
}

TEST_CASE("Build rules - power_balance() below power_drain() of a structure builds a windtrap", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.drains = {{structureID::PALACE, 80}};
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {
        buildRule(brains::RuleAction::BUILD_STRUCTURE, 1, {brains::Condition{brains::Comparison{
            brains::PlayerValue{brains::PlayerSensor::POWER_BALANCE}, brains::CompareOp::LESS,
            brains::PlayerValue{brains::PlayerSensor::POWER_DRAIN, structureID::PALACE}}}})}});

    blackboard.power = 80;
    tick(runner, blackboard, commander, 1);
    CHECK(commander.built.empty());

    blackboard.power = 79; // not enough for the palace (80)
    tick(runner, blackboard, commander, 1);
    CHECK(commander.built.size() == 1);
}

TEST_CASE("Build rules - the construction channel takes one action per tick, the highest priority first", "[ai][build]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {
        buildRule(brains::RuleAction::PLACE_STRUCTURE, 1),
        buildRule(brains::RuleAction::BUILD_STRUCTURE, 2),
        buildRule(brains::RuleAction::TRAIN_UNIT, 0),
    }});

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.built == std::vector<structureID>{structureID::REFINERY});
    REQUIRE(commander.placed == 0);
    REQUIRE(commander.trained.size() == 1); // production is another channel

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.built.size() == 2);
    REQUIRE(commander.placed == 0); // the same one wins again, as the rules do not change
}

TEST_CASE("Build rules - a rule whose action did nothing does not take the channel and is due again next tick", "[ai][build]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    commander.canBuild = false;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {
        buildRule(brains::RuleAction::BUILD_STRUCTURE, 2),
        buildRule(brains::RuleAction::PLACE_STRUCTURE, 1),
    }});

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.built.empty());
    REQUIRE(commander.placed == 1); // the lower one is not starved

    commander.canBuild = true;
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.built == std::vector<structureID>{structureID::REFINERY}); // due at once, no new cooldown
    REQUIRE(commander.placed == 1);
}

// the campaign rules rebuild and scout once game_time() is past 4 minutes
constexpr int AFTER_QUIET_START = 2401;

// the rebuild rules are loaded by the rule that wakes the player up, in the tick after the wake-up condition holds
void canLoadAwakeRules(FakeCommander &commander)
{
    commander.files["AwakeCommon.brn"] = shippedRules("AwakeCommon.brn");
}

TEST_CASE("Shipped campaign rules - nothing is rebuilt or scouted for 4 minutes, unless the enemy is detected", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.lost = {{structureID::WINDTRAP, 1}};
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    blackboard.structures = {{structureID::LIGHTFACTORY, 1}};
    blackboard.yardIdle = true;
    blackboard.affordableStructures = {structureID::WINDTRAP};
    FakeCommander commander;
    commander.canScout = true;
    canLoadAwakeRules(commander);
    brains::AIRuleRunner runner = campaignRunner();
    brains::ScriptMemory memory;

    blackboard.time = AFTER_QUIET_START - 1;
    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(commander.built.empty());
    REQUIRE(commander.scoutCalls == 0);

    blackboard.time = AFTER_QUIET_START;
    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(commander.built.empty()); // this tick loads the rebuild rules
    REQUIRE(commander.scoutCalls == 1);
    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(commander.built == std::vector<structureID>{structureID::WINDTRAP});
}

TEST_CASE("Shipped campaign rules - detecting the enemy ends the quiet start", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.lost = {{structureID::WINDTRAP, 1}};
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    blackboard.yardIdle = true;
    blackboard.affordableStructures = {structureID::WINDTRAP};
    blackboard.enemyDetected = true;
    FakeCommander commander;
    canLoadAwakeRules(commander);
    brains::AIRuleRunner runner = campaignRunner();

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.built.empty()); // the rebuild rules are loaded in this tick
    tick(runner, blackboard, commander, 1);

    REQUIRE(commander.built == std::vector<structureID>{structureID::WINDTRAP});
}

TEST_CASE("Shipped campaign rules - a destroyed structure is rebuilt when the yard is idle and the credits are there", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.time = AFTER_QUIET_START;
    blackboard.lost = {{structureID::WINDTRAP, 1}};
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    FakeCommander commander;
    canLoadAwakeRules(commander);
    brains::AIRuleRunner runner = campaignRunner();

    tick(runner, blackboard, commander, 2); // the first loads the rebuild rules
    REQUIRE(commander.built.empty()); // the yard is busy

    blackboard.yardIdle = true;
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.built.empty()); // no credits

    blackboard.affordableStructures = {structureID::WINDTRAP};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.built == std::vector<structureID>{structureID::WINDTRAP});
}

TEST_CASE("Shipped campaign rules - windtrap, refinery and factories are rebuilt first, silo and turrets last", "[ai][build]")
{
    // the order of the list in AwakeCommon.brn
    const std::vector<structureID> order = {
        structureID::WINDTRAP, structureID::REFINERY, structureID::HEAVYFACTORY, structureID::LIGHTFACTORY, structureID::BARRACKS,
        structureID::WOR, structureID::HIGHTECH, structureID::IX, structureID::REPAIR, structureID::RADAR, structureID::STARPORT,
        structureID::PALACE, structureID::SILO, structureID::TURRET, structureID::RTURRET, structureID::SLAB1, structureID::SLAB4,
        structureID::WALL};
    FakeBlackboard blackboard;
    blackboard.time = AFTER_QUIET_START;
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    blackboard.yardIdle = true;
    for (const structureID type : order) {
        blackboard.lost[type] = 1;
        blackboard.affordableStructures.insert(type);
    }
    FakeCommander commander;
    canLoadAwakeRules(commander);
    brains::AIRuleRunner runner = campaignRunner();

    tick(runner, blackboard, commander, 1); // loads the rebuild rules
    for (const structureID type : order) {
        tick(runner, blackboard, commander, 1);
        REQUIRE(commander.built.back() == type);
        blackboard.lost.erase(type);
    }
    CHECK(commander.built == order);
}

TEST_CASE("Shipped campaign rules - a finished structure is placed, and goes before a new one is started", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.time = AFTER_QUIET_START;
    blackboard.lost = {{structureID::WINDTRAP, 1}};
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    blackboard.yardIdle = true;
    blackboard.affordableStructures = {structureID::WINDTRAP};
    blackboard.awaitingPlacement = true;
    FakeCommander commander;
    brains::AIRuleRunner runner = campaignRunner();

    tick(runner, blackboard, commander, 1);

    REQUIRE(commander.placed == 1);
    REQUIRE(commander.built.empty());
}

TEST_CASE("Shipped campaign rules - an attacked or decaying structure is repaired when there are 50 credits", "[ai][defence]")
{
    for (const char *alarm : {"base_attacked", "structure_decayed"}) {
        FakeBlackboard blackboard;
        blackboard.units = {{unitTypeID::HARVESTER, 2}};
        FakeCommander commander;
        brains::AIRuleRunner runner = campaignRunner();
        brains::ScriptMemory memory;
        memory.setVar(alarm, brains::ScriptValue{1});

        blackboard.credits = 49;
        runner.think(blackboard, memory, commander, true);
        REQUIRE(commander.repairs.empty());

        blackboard.credits = 50;
        memory.setVar(alarm, brains::ScriptValue{1});
        runner.think(blackboard, memory, commander, true);
        REQUIRE(commander.repairs == std::vector<int>{75});
        REQUIRE(memory.getVar(alarm) == brains::ScriptValue{0});
    }
}

TEST_CASE("Shipped campaign rules - an attack on a unit recalls the badly damaged ones", "[ai][defence]")
{
    FakeBlackboard blackboard;
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    FakeCommander commander;
    brains::AIRuleRunner runner = campaignRunner();
    brains::ScriptMemory memory;

    runner.think(blackboard, memory, commander, true);
    REQUIRE(commander.recalls.empty());

    memory.setVar("unit_attacked", brains::ScriptValue{1});
    runner.think(blackboard, memory, commander, true);

    REQUIRE(commander.recalls == std::vector<std::pair<int, std::optional<brains::SquadId>>>{{35, std::nullopt}});
    REQUIRE(commander.recallsNearFight == std::vector<std::optional<int>>{20});
    REQUIRE(memory.getVar("unit_attacked") == brains::ScriptValue{0});
}

TEST_CASE("Shipped campaign rules - idle units answer an attack on a structure or a harvester", "[ai][defence]")
{
    for (const char *alarm : {"base_attacked", "harvester_attacked"}) {
        FakeBlackboard blackboard;
        blackboard.units = {{unitTypeID::HARVESTER, 2}};
        blackboard.randomResult = 0;
        FakeCommander commander;
        brains::AIRuleRunner runner = campaignRunner();
        brains::ScriptMemory memory;
        memory.setVar("threat_cell", brains::ScriptValue{123});
        memory.setVar(alarm, brains::ScriptValue{1});

        runner.think(blackboard, memory, commander, true);

        REQUIRE(commander.threats.size() == 1);
        const auto &[cell, count, squad] = commander.threats.front();
        CAPTURE(std::to_underlying(cell), count);
        REQUIRE(cell == CellId{123});
        REQUIRE(count == 3);
        REQUIRE_FALSE(squad.has_value());
        REQUIRE(memory.getVar(alarm) == brains::ScriptValue{0});
    }
}

TEST_CASE("Shipped campaign rules - an attack on the construction yard or repair facility ejects units in repair", "[ai][defence]")
{
    for (const char *alarm : {"constyard_attacked", "repair_attacked"}) {
        FakeBlackboard blackboard;
        blackboard.units = {{unitTypeID::HARVESTER, 2}};
        FakeCommander commander;
        brains::AIRuleRunner runner = campaignRunner();
        brains::ScriptMemory memory;
        memory.setVar("threat_cell", brains::ScriptValue{123});
        memory.setVar(alarm, brains::ScriptValue{1});

        runner.think(blackboard, memory, commander, true);

        REQUIRE(commander.ejections == std::vector<CellId>{CellId{123}});
        REQUIRE(memory.getVar(alarm) == brains::ScriptValue{0});
    }
}

TEST_CASE("Shipped campaign rules - harvesters are replaced up to two, one at a time", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.enemyDetected = true;
    blackboard.units = {{unitTypeID::HARVESTER, 1}};
    blackboard.idleFactories = {structureID::HEAVYFACTORY};
    blackboard.affordableUnits = {unitTypeID::HARVESTER};
    FakeCommander commander;
    brains::AIRuleRunner runner = campaignRunner();

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.trained == std::vector<unitTypeID>{unitTypeID::HARVESTER});

    blackboard.beingTrained = {unitTypeID::HARVESTER};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.trained.size() == 1);

    blackboard.beingTrained.clear();
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.trained.size() == 1);
}

TEST_CASE("Shipped campaign rules - from mission 6 on harvesters are replaced up to four", "[ai][build]")
{
    for (const auto& [mission, kept] : {std::pair{5, 2}, std::pair{6, 4}, std::pair{9, 4}}) {
        CAPTURE(mission);
        for (int owned = 1; owned <= 4; owned++) {
            CAPTURE(owned);
            FakeBlackboard blackboard;
            blackboard.mission = mission;
            blackboard.enemyDetected = true;
            blackboard.units = {{unitTypeID::HARVESTER, owned}};
            blackboard.idleFactories = {structureID::HEAVYFACTORY};
            blackboard.affordableUnits = {unitTypeID::HARVESTER};
            FakeCommander commander;
            brains::AIRuleRunner runner = campaignRunner();

            tick(runner, blackboard, commander, 1);
            CHECK(std::ranges::count(commander.trained, unitTypeID::HARVESTER) == (owned < kept ? 1 : 0));
        }
    }
}

namespace {

brains::AIRule squadRule(brains::RuleAction action, int squad, int priority = 1)
{
    brains::AIRule rule = buildRule(action, priority);
    rule.squad = brains::SquadId{squad};
    rule.squadTarget = brains::SquadTarget::RANDOM_CELL;
    return rule;
}

brains::Condition isTrue(brains::PlayerSensor sensor, decltype(brains::PlayerValue::argument) argument)
{
    return brains::Condition{brains::Comparison{brains::PlayerValue{sensor, argument}, brains::CompareOp::EQUAL, brains::ScriptValue{1}}};
}

}

TEST_CASE("Squad rules - the actions reach the commander with their squad", "[ai][squad]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {
        squadRule(brains::RuleAction::ASSIGN_UNIT, 3),
        squadRule(brains::RuleAction::SELECT_SQUAD_TARGET, 3),
        squadRule(brains::RuleAction::RELEASE_SQUAD, 4),
    }});

    tick(runner, blackboard, commander, 1);

    CHECK(commander.assigned == std::vector<std::pair<brains::SquadId, unitTypeID>>{{brains::SquadId{3}, unitTypeID::HARVESTER}});
    CHECK(commander.selected == std::vector<brains::SquadId>{brains::SquadId{3}});
    CHECK(commander.released == std::vector<brains::SquadId>{brains::SquadId{4}});
}

TEST_CASE("Squad rules - a squad gets one order per tick, and a move that did nothing does not take it", "[ai][squad]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {
        squadRule(brains::RuleAction::MOVE_SQUAD, 1, 2),
        squadRule(brains::RuleAction::MOVE_SQUAD, 1, 1),
        squadRule(brains::RuleAction::MOVE_SQUAD, 2, 0),
    }});

    tick(runner, blackboard, commander, 1);
    CHECK(commander.moved_squads == std::vector<brains::SquadId>{brains::SquadId{1}, brains::SquadId{2}});

    commander.canDo = false;
    commander.moved_squads.clear();
    tick(runner, blackboard, commander, 1);
    CHECK(commander.moved_squads.empty());
}

TEST_CASE("Squad rules - the sensors ask the blackboard about the squad", "[ai][squad]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRule rule = squadRule(brains::RuleAction::MOVE_SQUAD, 1);
    rule.when = {isTrue(brains::PlayerSensor::SQUAD_HAS_TARGET, brains::SquadId{1}),
                 isTrue(brains::PlayerSensor::SQUAD_ARRIVED, brains::SquadId{1}),
                 brains::Condition{brains::Comparison{brains::PlayerValue{brains::PlayerSensor::SQUAD_SIZE, brains::SquadId{1}},
                                                      brains::CompareOp::EQUAL, brains::ScriptValue{2}}},
                 brains::Condition{brains::Comparison{brains::PlayerValue{brains::PlayerSensor::IDLE_UNIT_COUNT, unitTypeID::TRIKE},
                                                      brains::CompareOp::EQUAL, brains::ScriptValue{1}}}};
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {rule}});

    tick(runner, blackboard, commander, 1);
    CHECK(commander.moved_squads.empty());

    blackboard.squadTargets = {brains::SquadId{1}};
    blackboard.arrived = {brains::SquadId{1}};
    blackboard.squadSizes = {{brains::SquadId{1}, 2}};
    blackboard.idleUnits = {{unitTypeID::TRIKE, 1}};
    tick(runner, blackboard, commander, 1);
    CHECK(commander.moved_squads.size() == 1);
}

TEST_CASE("Squad rules - a rule can wait for the enemy to be detected", "[ai][squad]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRule rule = squadRule(brains::RuleAction::MOVE_SQUAD, 1);
    rule.when = {isTrue(brains::PlayerSensor::ENEMY_DETECTED, std::monostate{})};
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {rule}});

    tick(runner, blackboard, commander, 1);
    CHECK(commander.moved_squads.empty());

    blackboard.enemyDetected = true;
    tick(runner, blackboard, commander, 1);
    CHECK(commander.moved_squads.size() == 1);
}

TEST_CASE("Shipped campaign rules - every house trains its own scout when it has none", "[ai][squad]")
{
    // what each campaign tech tree offers from the light factory, at the start and from mission 3 on
    const std::vector<std::pair<std::set<unitTypeID>, unitTypeID>> houses = {
        {{unitTypeID::TRIKE, unitTypeID::QUAD}, unitTypeID::TRIKE},  // Atreides
        {{unitTypeID::RAIDER, unitTypeID::QUAD}, unitTypeID::RAIDER}, // Ordos
        {{unitTypeID::QUAD}, unitTypeID::QUAD},                       // Harkonnen, Sardaukar
    };
    for (const auto &[offered, scout] : houses) {
        FakeBlackboard blackboard;
        blackboard.time = AFTER_QUIET_START;
        blackboard.units = {{unitTypeID::HARVESTER, 2}};
        blackboard.structures = {{structureID::LIGHTFACTORY, 1}};
        blackboard.idleFactories = {structureID::LIGHTFACTORY};
        blackboard.affordableUnits = offered;
        blackboard.buildableUnits = offered;
        FakeCommander commander;
        brains::AIRuleRunner runner = campaignRunner();

        tick(runner, blackboard, commander, 1);
        CHECK(commander.trained == std::vector<unitTypeID>{scout});

        blackboard.unassignedUnits = {{scout, 1}};
        tick(runner, blackboard, commander, 1);
        CHECK(commander.trained.size() == 1);
    }
}

TEST_CASE("Shipped campaign rules - the scout explores until an enemy is detected", "[ai][squad]")
{
    FakeBlackboard blackboard;
    blackboard.time = AFTER_QUIET_START;
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    blackboard.structures = {{structureID::LIGHTFACTORY, 1}};
    FakeCommander commander;
    commander.canScout = true;
    brains::AIRuleRunner runner = campaignRunner();

    tick(runner, blackboard, commander, 2);
    REQUIRE(commander.scoutCalls == 2);

    blackboard.enemyDetected = true;
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.scoutCalls == 2);
}

TEST_CASE("Shipped campaign rules - without vehicles one soldier, or else one trooper, scouts", "[ai][squad]")
{
    // mission 2: Atreides and Ordos have a barracks, Harkonnen a WOR
    const std::vector<std::pair<structureID, unitTypeID>> houses = {
        {structureID::BARRACKS, unitTypeID::SOLDIER},
        {structureID::WOR, unitTypeID::TROOPER},
    };
    for (const auto &[factory, scout] : houses) {
        FakeBlackboard blackboard;
        blackboard.time = AFTER_QUIET_START;
        blackboard.units = {{unitTypeID::HARVESTER, 2}};
        blackboard.structures = {{factory, 1}};
        blackboard.idleFactories = {factory};
        blackboard.affordableUnits = {scout};
        blackboard.buildableUnits = {scout};
        blackboard.squadSizes = {{brains::SquadId{3}, 3}}; // the attack squad is full
        FakeCommander commander;
        commander.canScout = true;
        brains::AIRuleRunner runner = campaignRunner();

        tick(runner, blackboard, commander, 1);

        CHECK(commander.trained == std::vector<unitTypeID>{scout});
        CHECK(std::ranges::count(commander.scoutedWith, std::optional<unitTypeID>{scout}) == 1);
    }
}

TEST_CASE("Shipped campaign rules - harvesters, attack groups and the death hand wait for the enemy to be detected", "[ai][squad]")
{
    FakeBlackboard blackboard;
    blackboard.time = AFTER_QUIET_START;
    blackboard.mission = 2;
    blackboard.units = {{unitTypeID::HARVESTER, 1}};
    blackboard.structures = {{structureID::LIGHTFACTORY, 1}};
    blackboard.idleFactories = {structureID::HEAVYFACTORY, structureID::BARRACKS};
    blackboard.affordableUnits = {unitTypeID::HARVESTER, unitTypeID::SOLDIER};
    blackboard.buildableUnits = {unitTypeID::HARVESTER, unitTypeID::SOLDIER};
    blackboard.readySpecials = {brains::SpecialType::DEATHHAND};
    FakeCommander commander;
    commander.specialsWaiting = {brains::SpecialType::DEATHHAND};
    brains::AIRuleRunner runner = campaignRunner();
    brains::ScriptMemory memory;

    tick(runner, blackboard, commander, 3, false, &memory);
    REQUIRE(commander.trained.empty());
    REQUIRE(commander.launched.empty());

    blackboard.enemyDetected = true;
    tick(runner, blackboard, commander, 1, false, &memory);
    CHECK(std::ranges::count(commander.trained, unitTypeID::HARVESTER) == 1);
    CHECK(std::ranges::count(commander.trained, unitTypeID::SOLDIER) == 1);
    CHECK(commander.launched.size() == 1);
}

TEST_CASE("Shipped campaign rules - the death hand is fired as soon as it is ready", "[ai][special]")
{
    FakeBlackboard blackboard;
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    blackboard.enemyDetected = true;
    FakeCommander commander;
    brains::AIRuleRunner runner = campaignRunner();

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.launched.empty());

    blackboard.readySpecials = {brains::SpecialType::DEATHHAND};
    commander.specialsWaiting = {brains::SpecialType::DEATHHAND};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.launched.size() == 1);
    CHECK(commander.launched[0].first == brains::SpecialType::DEATHHAND);
}

TEST_CASE("Shipped campaign rules - the saboteur is sent at an enemy structure", "[ai][special]")
{
    FakeBlackboard blackboard;
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    blackboard.enemyDetected = true;
    blackboard.idleUnits = {{unitTypeID::SABOTEUR, 1}};
    FakeCommander commander;
    brains::AIRuleRunner runner = campaignRunner();

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.assigned == std::vector<std::pair<brains::SquadId, unitTypeID>>{{brains::SquadId{5}, unitTypeID::SABOTEUR}});

    blackboard.idleUnits.clear();
    blackboard.squadSizes = {{brains::SquadId{5}, 1}};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.selected == std::vector<brains::SquadId>{brains::SquadId{5}});

    blackboard.squadTargets = {brains::SquadId{5}};
    tick(runner, blackboard, commander, 1);
    CHECK(commander.moved_squads == std::vector<brains::SquadId>{brains::SquadId{5}});
}

TEST_CASE("Shipped campaign rules - a house without vehicles trains a soldier to scout, then one for the attack", "[ai][squad]")
{
    FakeBlackboard blackboard;
    blackboard.time = AFTER_QUIET_START;
    blackboard.mission = 2;
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    blackboard.idleFactories = {structureID::BARRACKS};
    blackboard.affordableUnits = {unitTypeID::SOLDIER};
    blackboard.buildableUnits = {unitTypeID::SOLDIER};
    FakeCommander commander;
    brains::AIRuleRunner runner = campaignRunner();

    tick(runner, blackboard, commander, 1);

    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::SOLDIER}); // the scout

    blackboard.enemyDetected = true;
    tick(runner, blackboard, commander, 1);

    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::SOLDIER, unitTypeID::SOLDIER});
}

namespace {

// the numbers the campaign rules roll for their attack groups; with most, every chance() gives its highest number
std::map<std::string, int> rolledGroups(int mission, houseID house, bool most)
{
    FakeBlackboard blackboard;
    blackboard.enemyDetected = true;
    blackboard.mission = mission;
    blackboard.highestRolls = most;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner = campaignRunner(house);
    tick(runner, blackboard, commander, 1, false, &memory);

    std::map<std::string, int> rolled;
    for (const auto &name : {"want_sol", "want_inf", "want_trike", "want_quad", "main_quad", "main_tank", "main_launcher",
                             "main_siege", "main_devastator", "main_sonic", "main_deviator", "extra_tank", "extra_launcher",
                             "extra_siege", "air_orni"}) {
        const int value = std::to_underlying(memory.getVar(name).value_or(brains::ScriptValue{0}));
        if (value != 0) rolled[name] = value;
    }
    return rolled;
}

using Groups = std::map<std::string, int>;

}

TEST_CASE("Shipped campaign rules - a house file and the common file have no rule of the same name", "[ai][squad]")
{
    // a loaded rule replaces the running rule of the same name
    for (houseID house : {houseID::ATREIDES, houseID::HARKONNEN, houseID::ORDOS, houseID::SARDAUKAR}) {
        const std::size_t own = shippedRules("CampaignRules" + campaignHouseName(house) + ".brn").rules.size();
        const std::size_t common = shippedRules("CampaignRulesCommon.brn").rules.size();
        CHECK(campaignRunner(house).snapshot({}).rules.size() == own + common);
    }
}

// a campaign runner, ticked until the common rules are loaded, with what the awake rules need to be loaded as well
struct AwakeCampaign {
    brains::AIRuleRunner runner;
    FakeCommander commander;
    FakeBlackboard blackboard;
    brains::ScriptMemory memory;

    explicit AwakeCampaign(houseID house) : runner(shippedRules("CampaignRules" + campaignHouseName(house) + ".brn"))
    {
        commander.files["CampaignRulesCommon.brn"] = shippedRules("CampaignRulesCommon.brn");
        commander.files["AwakeCommon.brn"] = shippedRules("AwakeCommon.brn");
    }

    std::size_t ruleCount() const { return runner.snapshot(memory).rules.size(); }
};

TEST_CASE("Shipped campaign rules - the rebuild rules wait for the game time or the enemy, then load once", "[ai][once]")
{
    for (houseID house : {houseID::ATREIDES, houseID::HARKONNEN, houseID::ORDOS, houseID::SARDAUKAR}) {
        const std::size_t awake = shippedRules("AwakeCommon.brn").rules.size();
        REQUIRE(awake == 1);

        AwakeCampaign quiet(house);
        quiet.blackboard.time = 2400;
        tick(quiet.runner, quiet.blackboard, quiet.commander, 5, false, &quiet.memory);
        CHECK(quiet.commander.filesAsked == std::vector<std::string>{"CampaignRulesCommon.brn"});
        const std::size_t before = quiet.ruleCount();

        quiet.blackboard.time = 2401;
        tick(quiet.runner, quiet.blackboard, quiet.commander, 5, false, &quiet.memory);
        CHECK(quiet.commander.filesAsked == std::vector<std::string>{"CampaignRulesCommon.brn", "AwakeCommon.brn"});
        // the rules came and the rule that loads them went
        CHECK(quiet.ruleCount() == before + awake - 1);

        AwakeCampaign attacked(house);
        attacked.blackboard.enemyDetected = true;
        tick(attacked.runner, attacked.blackboard, attacked.commander, 5, false, &attacked.memory);
        CHECK(attacked.commander.filesAsked == std::vector<std::string>{"CampaignRulesCommon.brn", "AwakeCommon.brn"});
        CHECK(attacked.ruleCount() == before + awake - 1);
    }
}

TEST_CASE("Shipped campaign rules - the attack groups differ per mission", "[ai][squad]")
{
    CHECK(rolledGroups(1, houseID::ATREIDES, true).empty());
    CHECK(rolledGroups(2, houseID::ATREIDES, true) == Groups{{"want_sol", 2}, {"want_inf", 1}});
    CHECK(rolledGroups(3, houseID::ATREIDES, true) ==
          Groups{{"want_sol", 3}, {"want_inf", 2}, {"want_trike", 1}, {"want_quad", 2}});
    CHECK(rolledGroups(4, houseID::ATREIDES, true) ==
          Groups{{"want_inf", 5}, {"want_trike", 1}, {"want_quad", 3}, {"main_quad", 1}, {"main_tank", 3}});
    // the highest roll of a percentage leaves out what is not certain
    CHECK(rolledGroups(5, houseID::ATREIDES, true) ==
          Groups{{"want_inf", 5}, {"want_trike", 1}, {"want_quad", 2}, {"main_tank", 4}, {"extra_tank", 2}});
    CHECK(rolledGroups(5, houseID::ATREIDES, false) ==
          Groups{{"want_inf", 2}, {"want_trike", 1}, {"want_quad", 1}, {"main_quad", 1}, {"main_tank", 1},
                 {"main_launcher", 1}, {"extra_tank", 2}, {"extra_launcher", 1}});
    CHECK(rolledGroups(7, houseID::ATREIDES, false) ==
          Groups{{"want_inf", 1}, {"want_trike", 1}, {"want_quad", 1}, {"main_quad", 1}, {"main_tank", 2},
                 {"main_launcher", 1}, {"main_siege", 3}, {"extra_tank", 2}, {"extra_launcher", 1}, {"extra_siege", 1},
                 {"air_orni", 1}});
    CHECK(rolledGroups(9, houseID::ATREIDES, true) ==
          Groups{{"want_inf", 2}, {"want_trike", 2}, {"want_quad", 2}, {"main_launcher", 3}, {"main_siege", 6},
                 {"main_devastator", 2}, {"main_sonic", 2}, {"main_deviator", 2}, {"extra_tank", 2},
                 {"extra_launcher", 2}, {"air_orni", 2}});
}

TEST_CASE("Shipped campaign rules - the attack groups differ per house", "[ai][squad]")
{
    CHECK(rolledGroups(3, houseID::HARKONNEN, true).at("want_quad") == 4);
    CHECK(rolledGroups(4, houseID::SARDAUKAR, false).at("want_quad") == 2);
    CHECK(rolledGroups(5, houseID::HARKONNEN, true).at("want_quad") == 3);
    CHECK(rolledGroups(5, houseID::ORDOS, false).at("main_tank") == 4);
    CHECK(rolledGroups(5, houseID::ORDOS, true).at("main_tank") == 5);
    CHECK(rolledGroups(7, houseID::ORDOS, true).at("main_tank") == 5);
    CHECK(rolledGroups(7, houseID::ORDOS, true).at("main_siege") == 5);
    CHECK(rolledGroups(9, houseID::ORDOS, true).at("main_tank") == 5);
    CHECK_FALSE(rolledGroups(9, houseID::SARDAUKAR, true).contains("air_orni"));
}

TEST_CASE("Shipped campaign rules - foot soldiers are troopers for Harkonnen and Sardaukar", "[ai][squad]")
{
    for (houseID house : {houseID::ATREIDES, houseID::ORDOS, houseID::HARKONNEN, houseID::SARDAUKAR}) {
        const bool heavy = house == houseID::HARKONNEN || house == houseID::SARDAUKAR;
        FakeBlackboard blackboard;
        blackboard.mission = 2;
        blackboard.units = {{unitTypeID::HARVESTER, 2}};
        blackboard.enemyDetected = true;
        blackboard.idleUnits = {{unitTypeID::SOLDIER, 1}, {unitTypeID::TROOPER, 1}};
        FakeCommander commander;
        brains::AIRuleRunner runner = campaignRunner(house);

        tick(runner, blackboard, commander, 1);

        CHECK(commander.assigned == std::vector<std::pair<brains::SquadId, unitTypeID>>{
                  {brains::SquadId{3}, heavy ? unitTypeID::TROOPER : unitTypeID::SOLDIER}});
    }
}

TEST_CASE("Shipped campaign rules - a group waits for every unit it can build, leaves, and is made again", "[ai][squad]")
{
    const brains::SquadId MAIN{2};
    FakeBlackboard blackboard;
    blackboard.mission = 4; // lowest rolls: one quad and one tank
    blackboard.units = {{unitTypeID::HARVESTER, 2}};
    blackboard.enemyDetected = true;
    blackboard.idleFactories = {structureID::HEAVYFACTORY};
    blackboard.affordableUnits = {unitTypeID::TANK};
    blackboard.buildableUnits = {unitTypeID::TANK, unitTypeID::QUAD};
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner = campaignRunner();
    const auto think = [&] { tick(runner, blackboard, commander, 1, false, &memory); };
    const auto selectedMain = [&] { return std::ranges::count(commander.selected, MAIN); };

    think();
    REQUIRE(commander.trained == std::vector<unitTypeID>{unitTypeID::TANK});

    blackboard.squadSizes = {{MAIN, 1}};
    blackboard.squadUnits = {{{MAIN, unitTypeID::TANK}, 1}};
    think();
    REQUIRE(selectedMain() == 0); // the quad is missing

    blackboard.buildableUnits = {unitTypeID::TANK}; // no light factory: leave without the quad
    think();
    REQUIRE(selectedMain() == 1);

    blackboard.squadTargets = {MAIN};
    think();
    REQUIRE(std::ranges::count(commander.moved_squads, MAIN) == 1);
    commander.trained.clear();

    blackboard.squadUnits.clear(); // it lost its tank, but the group is not refilled while units are left
    think();
    REQUIRE(commander.trained.empty());

    blackboard.squadSizes.clear();
    blackboard.squadTargets.clear();
    think();
    REQUIRE(std::ranges::count(commander.released, MAIN) == 1);
    think();
    REQUIRE(commander.trained == std::vector<unitTypeID>{unitTypeID::TANK});
}

namespace {

// the generic rules of docs/ai-rules.md: one set of rules that fills every squad template
brains::AIRuleSet templateRules()
{
    const auto path = std::filesystem::temp_directory_path() / "d2tm_test_runner_templates.brn";
    std::ofstream(path) <<
        "[Meta]\nname = test\n"
        "[SquadTemplate: Escort]\ncomposition = TANK:2, TROOPER:1\n"
        "[Rule: Train]\nWHEN NOT squad_complete(THIS_SQUAD) AND NOT squad_missing_idle(THIS_SQUAD) AND NOT squad_missing_training(THIS_SQUAD)\n"
        "DO train_missing_unit()\nSQUAD EACH_TEMPLATE\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: Gather]\nWHEN squad_missing_idle(THIS_SQUAD)\nDO assign_missing_unit()\nSQUAD EACH_TEMPLATE\nPRIORITY 1\nCOOLDOWN 0\n";
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    REQUIRE(AIRulesLoader().load(path.string(), rules, errors));
    std::filesystem::remove(path);
    return rules;
}

const brains::SquadId ESCORT = brains::FIRST_TEMPLATE_SQUAD;

}

TEST_CASE("Squad templates - one rule trains the first missing unit of every template", "[ai][squad]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(templateRules());

    tick(runner, blackboard, commander, 1);
    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::TANK});

    // one tank is there, the second is still the first missing slot
    commander.trained.clear();
    blackboard.squadUnits = {{{ESCORT, unitTypeID::TANK}, 1}};
    tick(runner, blackboard, commander, 1);
    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::TANK});

    // the tanks are there: the trooper is next
    commander.trained.clear();
    blackboard.squadUnits = {{{ESCORT, unitTypeID::TANK}, 2}};
    tick(runner, blackboard, commander, 1);
    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::TROOPER});
}

TEST_CASE("Squad templates - an idle unit of the missing type joins instead of a new one being trained", "[ai][squad]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(templateRules());
    blackboard.idleUnits = {{unitTypeID::TANK, 1}};

    tick(runner, blackboard, commander, 1);

    CHECK(commander.trained.empty());
    CHECK(commander.assigned == std::vector<std::pair<brains::SquadId, unitTypeID>>{{ESCORT, unitTypeID::TANK}});
}

TEST_CASE("Squad templates - a unit that is in production is waited for", "[ai][squad]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(templateRules());
    blackboard.beingTrained = {unitTypeID::TANK};

    tick(runner, blackboard, commander, 3);

    CHECK(commander.trained.empty());
    CHECK(commander.assigned.empty());
}

TEST_CASE("Squad templates - a complete squad asks for nothing", "[ai][squad]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(templateRules());
    blackboard.squadUnits = {{{ESCORT, unitTypeID::TANK}, 3}, {{ESCORT, unitTypeID::TROOPER}, 1}};
    blackboard.idleUnits = {{unitTypeID::TANK, 1}};

    tick(runner, blackboard, commander, 3);

    CHECK(commander.trained.empty());
    CHECK(commander.assigned.empty());
}

TEST_CASE("Squad templates - the composition finds the first slot that lacks units", "[ai][squad]")
{
    const brains::SquadComposition composition{ESCORT, {{unitTypeID::TANK, brains::UnitCount{2}}, {unitTypeID::TROOPER, brains::UnitCount{1}}}};
    CHECK(composition.nextMissing([](unitTypeID) { return 0; }) == unitTypeID::TANK);
    CHECK(composition.nextMissing([](unitTypeID type) { return type == unitTypeID::TANK ? 2 : 0; }) == unitTypeID::TROOPER);
    CHECK_FALSE(composition.nextMissing([](unitTypeID) { return 5; }).has_value());
}

TEST_CASE("Squad templates - the units that are in no squad can be counted and can cover a composition", "[ai][squad]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    const brains::SquadComposition escort{ESCORT, {{unitTypeID::TANK, brains::UnitCount{2}}, {unitTypeID::TROOPER, brains::UnitCount{1}}}};
    brains::AIRule count = buildRule(brains::RuleAction::SET, 1);
    count.assignment = brains::Assignment{"free_tanks", brains::PlayerValue{brains::PlayerSensor::UNASSIGNED_UNIT_COUNT, unitTypeID::TANK}};
    brains::AIRule assemble = buildRule(brains::RuleAction::TRAIN_UNIT, 1);
    assemble.when = {isTrue(brains::PlayerSensor::CAN_ASSEMBLE_SQUAD, escort)};
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .stateVariables = {}, .rules = {count, assemble}});
    brains::ScriptMemory memory;

    blackboard.unassignedUnits = {{unitTypeID::TANK, 2}};
    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(memory.getVar("free_tanks") == brains::ScriptValue{2});
    CHECK(commander.trained.empty()); // no trooper

    blackboard.unassignedUnits = {{unitTypeID::TANK, 3}, {unitTypeID::TROOPER, 1}};
    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(memory.getVar("free_tanks") == brains::ScriptValue{3});
    CHECK(commander.trained.size() == 1);
}

TEST_CASE("AI rules - chance() is a random whole number from the first to the second number", "[ai][player]")
{
    FakeBlackboard blackboard;
    blackboard.randomResult = 3;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nroll = 0\n"
        "[Rule: a]\nWHEN roll IS 0\nDO SET roll TO chance(5, 10)\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1, false, &memory);

    REQUIRE(blackboard.randomBelow == 6); // 5, 6, 7, 8, 9 or 10
    REQUIRE(memory.getVar("roll") == brains::ScriptValue{8});
}

TEST_CASE("Starport rules - the starport channel takes one order per tick, the highest priority first", "[ai][starport]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    commander.starportOffers = {unitTypeID::TANK, unitTypeID::QUAD};
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: siege tank]\nWHEN starport_accepts_orders()\nDO order_from_starport(SIEGETANK)\nPRIORITY 3\nCOOLDOWN 0\n"
        "[Rule: tank]\nWHEN starport_accepts_orders()\nDO order_from_starport(TANK)\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: quad]\nWHEN starport_accepts_orders()\nDO order_from_starport(QUAD)\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.ordered.empty());

    blackboard.starportOpen = true;
    tick(runner, blackboard, commander, 1);
    // the siege tank is not offered: that rule does not take the channel, the tank goes, the quad waits
    REQUIRE(commander.ordered == std::vector<unitTypeID>{unitTypeID::TANK});
}

TEST_CASE("Upgrade rules - start_upgrade() has no channel, and a rule that does nothing is due again next tick", "[ai][upgrade]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: launcher]\nWHEN 0 < money()\nDO start_upgrade(HEAVYFCTRY_LAUNCHER)\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: quad]\nWHEN 0 < money()\nDO start_upgrade(LIGHTFCTRY_QUAD)\nPRIORITY 1\nCOOLDOWN 0\n"));
    blackboard.credits = 500;

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.upgradesStarted.empty());

    // the quad upgrade goes, the launcher one is still not offered and tries again
    commander.upgradesOffered = {upgradeTypeID::LIGHTFCTRY_QUAD};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.upgradesStarted == std::vector<upgradeTypeID>{upgradeTypeID::LIGHTFCTRY_QUAD});

    // both are offered: no channel, so both start in the same tick, the higher priority first
    commander.upgradesOffered = {upgradeTypeID::HEAVYFCTRY_LAUNCHER, upgradeTypeID::LIGHTFCTRY_QUAD};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.upgradesStarted == std::vector<upgradeTypeID>{upgradeTypeID::LIGHTFCTRY_QUAD, upgradeTypeID::HEAVYFCTRY_LAUNCHER, upgradeTypeID::LIGHTFCTRY_QUAD});
}

TEST_CASE("Upgrade rules - upgrade_available(), is_upgrading() and upgrade_applied() read the named upgrade", "[ai][upgrade]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\noffered = 0\nrunning = 0\ndone = 0\n"
        "[Rule: offered]\nWHEN 0 < 1\nDO SET offered TO upgrade_available(HITECH_ORNI)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: running]\nWHEN 0 < 1\nDO SET running TO is_upgrading(HITECH_ORNI)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: done]\nWHEN 0 < 1\nDO SET done TO upgrade_applied(HITECH_ORNI)\nPRIORITY 1\nCOOLDOWN 0\n"));
    const auto read = [&](const char *name) {
        return std::to_underlying(*memory.getVar(name));
    };

    blackboard.offeredUpgrades = {upgradeTypeID::HITECH_ORNI};
    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(read("offered") == 1);
    CHECK(read("running") == 0);
    CHECK(read("done") == 0);

    blackboard.offeredUpgrades = {};
    blackboard.runningUpgrades = {upgradeTypeID::HITECH_ORNI};
    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(read("offered") == 0);
    CHECK(read("running") == 1);

    blackboard.runningUpgrades = {};
    blackboard.appliedUpgrades = {upgradeTypeID::HITECH_ORNI};
    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(read("running") == 0);
    CHECK(read("done") == 1);
}

TEST_CASE("Special rules - launch_special() passes the target on, and is due again while nothing waits", "[ai][special]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nspot = 42\n"
        "[Rule: hand]\nWHEN 0 < money()\nDO launch_special(DEATHHAND)\nPRIORITY 2\nCOOLDOWN 5\n"
        "[Rule: cell]\nWHEN 0 < money()\nDO launch_special(DEATHHAND, spot)\nPRIORITY 1\nCOOLDOWN 5\n"));
    blackboard.credits = 500;

    tick(runner, blackboard, commander, 5);
    REQUIRE(commander.launched.empty());

    // ready after the wait: both go on the next tick, without a new cooldown
    commander.specialsWaiting = {brains::SpecialType::DEATHHAND};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.launched.size() == 2);
    CHECK(commander.launched[0].first == brains::SpecialType::DEATHHAND);
    CHECK(commander.launched[0].second == brains::SpecialDestination{brains::SpecialTarget::ENEMY});
    CHECK(commander.launched[1].first == brains::SpecialType::DEATHHAND);
    CHECK(commander.launched[1].second == brains::SpecialDestination{CellId{42}});
}

namespace {

// the starport is open, the brain has the credits and every roll is the lowest: 1
struct ShippedSkirmishRules {
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner{shippedRules("SkirmishRules.brn")};

    ShippedSkirmishRules()
    {
        blackboard.starportOpen = true;
        blackboard.credits = 1500;
        commander.starportOffers = {unitTypeID::SIEGETANK, unitTypeID::LAUNCHER, unitTypeID::TANK, unitTypeID::QUAD};
    }

    void ticks(int times) { tick(runner, blackboard, commander, times, false, &memory); }
};

}

TEST_CASE("Shipped skirmish rules - a lucky roll every 15 ticks orders the first unit the starport offers", "[ai][starport]")
{
    ShippedSkirmishRules rules;
    rules.commander.starportOffers = {unitTypeID::LAUNCHER, unitTypeID::QUAD};

    rules.ticks(1); // the roll waits for the start (Start_Done) first
    REQUIRE(rules.commander.ordered.empty());

    rules.ticks(1);
    REQUIRE(rules.blackboard.randomBelow == 100);
    REQUIRE(rules.commander.ordered == std::vector<unitTypeID>{unitTypeID::LAUNCHER});

    rules.ticks(14);
    REQUIRE(rules.commander.ordered.size() == 1);
    rules.ticks(1);
    REQUIRE(rules.commander.ordered.size() == 2);
}

TEST_CASE("Shipped skirmish rules - a roll of 35 or less orders, 36 or more does not", "[ai][starport]")
{
    ShippedSkirmishRules rules;
    rules.ticks(2); // a start pause of 0, and a roll of 1
    REQUIRE(rules.commander.ordered.size() == 1);
    rules.blackboard.randomResult = 35; // a roll of 36
    rules.ticks(15);
    REQUIRE(rules.commander.ordered.size() == 1);

    rules.blackboard.randomResult = 34; // a roll of 35
    rules.ticks(15);
    REQUIRE(rules.commander.ordered.size() == 2);
}

TEST_CASE("Shipped skirmish rules - no order below 1500 credits, and a roll gives one try only", "[ai][starport]")
{
    ShippedSkirmishRules rules;
    rules.blackboard.credits = 1499;
    rules.ticks(2);
    REQUIRE(rules.commander.ordered.empty());

    // the credits come in after the roll: no order until the next roll
    rules.blackboard.credits = 5000;
    rules.ticks(14);
    REQUIRE(rules.commander.ordered.empty());
    rules.ticks(1);
    REQUIRE(rules.commander.ordered.size() == 1);
}

TEST_CASE("Shipped skirmish rules - no roll and no order while the starport does not accept orders", "[ai][starport]")
{
    ShippedSkirmishRules rules;
    rules.blackboard.starportOpen = false;
    rules.ticks(30);
    REQUIRE(rules.commander.ordered.empty());
    REQUIRE(rules.memory.getVar("starport_roll") == brains::ScriptValue{100});
}

TEST_CASE("AI rules - pause() checks no rule and counts no cooldown from the next tick on", "[ai][player]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nstarted = 0\n"
        "[Rule: pause]\nWHEN started IS 0\nDO pause(3)\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: start]\nWHEN started IS 0\nDO SET started TO 1\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: train]\nWHEN started IS 1\nDO train_unit(TANK)\nPRIORITY 0\nCOOLDOWN 2\n"));

    // tick 1 still runs to the end (train starts its COOLDOWN of 2); ticks 2, 3 and 4 are the pause
    tick(runner, blackboard, commander, 4, false, &memory);
    REQUIRE(memory.getVar("started") == brains::ScriptValue{1});
    REQUIRE(commander.trained.size() == 1);

    // the pause did not count: 2 inactive ticks are still left
    tick(runner, blackboard, commander, 2, false, &memory);
    REQUIRE(commander.trained.size() == 1);
    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(commander.trained.size() == 2);
}

TEST_CASE("AI rules - pause(chance()) pauses a random number of ticks", "[ai][player]")
{
    FakeBlackboard blackboard;
    blackboard.randomResult = 1;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nstarted = 0\n"
        "[Rule: pause]\nWHEN started IS 0\nDO pause(chance(2, 5))\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: start]\nWHEN started IS 0\nDO SET started TO 1\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: train]\nWHEN started IS 1\nDO train_unit(TANK)\nPRIORITY 0\nCOOLDOWN 2\n"));

    tick(runner, blackboard, commander, 4, false, &memory); // a pause of 2 + 1 = 3
    REQUIRE(blackboard.randomBelow == 4);
    REQUIRE(commander.trained.size() == 1);
    tick(runner, blackboard, commander, 2, false, &memory); // 2 inactive ticks of train are left
    REQUIRE(commander.trained.size() == 1);
    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(commander.trained.size() == 2);
}

TEST_CASE("Shipped skirmish rules - the first starport roll waits for the start pause", "[ai][starport]")
{
    ShippedSkirmishRules rules;
    rules.blackboard.randomResult = 24; // a start pause of 24 ticks, and a roll of 25

    // tick 1 starts the game, the next 24 are the pause
    rules.ticks(25);
    REQUIRE(rules.commander.ordered.empty());
    rules.ticks(1);
    REQUIRE(rules.commander.ordered == std::vector<unitTypeID>{unitTypeID::SIEGETANK});
}

namespace {

// SET roll TO <function> once, and what it gave
std::optional<brains::ScriptValue> rollOnce(const std::string &function, int randomResult, int *askedBelow = nullptr)
{
    FakeBlackboard blackboard;
    blackboard.randomResult = randomResult;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nroll = -100\n"
        "[Rule: a]\nWHEN roll IS -100\nDO SET roll TO " + function + "\nPRIORITY 1\nCOOLDOWN 0\n"));
    tick(runner, blackboard, commander, 1, false, &memory);
    if (askedBelow) {
        *askedBelow = blackboard.randomBelow;
    }
    return memory.getVar("roll");
}

// a pause of pauseTicks on the first tick, and a rule that trains a tank on every tick the rules are checked
struct PausedTraining {
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner;

    explicit PausedTraining(const std::string &pauseTicks) :
        runner(rulesFrom(
            "[StateVariables]\nstarted = 0\n"
            "[Rule: pause]\nWHEN started IS 0\nDO pause(" + pauseTicks + ")\nPRIORITY 3\nCOOLDOWN 0\n"
            "[Rule: start]\nWHEN started IS 0\nDO SET started TO 1\nPRIORITY 2\nCOOLDOWN 0\n"
            "[Rule: train]\nWHEN money() < 100\nDO train_unit(TANK)\nPRIORITY 1\nCOOLDOWN 0\n"))
    {
    }

    // how many tanks were trained after each of these ticks
    std::vector<std::size_t> trainedPerTick(int times)
    {
        std::vector<std::size_t> counts;
        for (int i = 0; i < times; i++) {
            tick(runner, blackboard, commander, 1, false, &memory);
            counts.push_back(commander.trained.size());
        }
        return counts;
    }
};

}

TEST_CASE("AI rules - chance() with equal numbers is always that number", "[ai][player]")
{
    int askedBelow = 0;
    REQUIRE(rollOnce("chance(7, 7)", 0, &askedBelow) == brains::ScriptValue{7});
    REQUIRE(askedBelow == 1);
}

TEST_CASE("AI rules - chance() reaches both of its numbers", "[ai][player]")
{
    REQUIRE(rollOnce("chance(1, 100)", 0) == brains::ScriptValue{1});
    REQUIRE(rollOnce("chance(1, 100)", 99) == brains::ScriptValue{100});
    REQUIRE(rollOnce("chance(0, 24)", 24) == brains::ScriptValue{24});
}

TEST_CASE("AI rules - chance() works below zero", "[ai][player]")
{
    int askedBelow = 0;
    REQUIRE(rollOnce("chance(-5, 5)", 0, &askedBelow) == brains::ScriptValue{-5});
    REQUIRE(askedBelow == 11);
    REQUIRE(rollOnce("chance(-5, 5)", 10) == brains::ScriptValue{5});
}

TEST_CASE("AI rules - chance() rolls anew every time it is asked", "[ai][player]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nroll = 0\n"
        "[Rule: a]\nWHEN money() < 100\nDO SET roll TO chance(1, 10)\nPRIORITY 1\nCOOLDOWN 0\n"));

    blackboard.randomResult = 2;
    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(memory.getVar("roll") == brains::ScriptValue{3});
    blackboard.randomResult = 6;
    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(memory.getVar("roll") == brains::ScriptValue{7});
}

TEST_CASE("Starport rules - while the highest rule can order, it takes the channel every tick", "[ai][starport]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    commander.starportOffers = {unitTypeID::SIEGETANK, unitTypeID::QUAD};
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: quad]\nWHEN money() < 100\nDO order_from_starport(QUAD)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: siege tank]\nWHEN money() < 100\nDO order_from_starport(SIEGETANK)\nPRIORITY 2\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 3);
    REQUIRE(commander.ordered == std::vector<unitTypeID>(3, unitTypeID::SIEGETANK));

    // the siege tank is no longer offered (or can not be paid): the quad gets the channel
    commander.starportOffers = {unitTypeID::QUAD};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.ordered.back() == unitTypeID::QUAD);
}

TEST_CASE("Starport rules - when nothing can be ordered, no rule takes the channel and none waits a new cooldown", "[ai][starport]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: tank]\nWHEN money() < 100\nDO order_from_starport(TANK)\nPRIORITY 2\nCOOLDOWN 5\n"
        "[Rule: quad]\nWHEN money() < 100\nDO order_from_starport(QUAD)\nPRIORITY 1\nCOOLDOWN 5\n"));

    tick(runner, blackboard, commander, 10);
    REQUIRE(commander.ordered.empty());

    // both are due again on the very next tick: the tank, the higher one, goes
    commander.starportOffers = {unitTypeID::TANK, unitTypeID::QUAD};
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.ordered == std::vector<unitTypeID>{unitTypeID::TANK});
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.ordered == std::vector<unitTypeID>{unitTypeID::TANK, unitTypeID::QUAD});
}

TEST_CASE("Starport rules - the starport and construction channels do not block each other", "[ai][starport]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    commander.canBuild = true;
    commander.starportOffers = {unitTypeID::TANK};
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: build]\nWHEN money() < 100\nDO build_structure(WINDTRAP)\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: order]\nWHEN money() < 100\nDO order_from_starport(TANK)\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.built == std::vector<structureID>{structureID::WINDTRAP});
    REQUIRE(commander.ordered == std::vector<unitTypeID>{unitTypeID::TANK});
}

TEST_CASE("Shipped skirmish rules - a roll on which nothing can be ordered is not tried again until the next roll", "[ai][starport]")
{
    ShippedSkirmishRules rules;
    rules.commander.starportOffers = {};
    rules.ticks(2); // the lucky roll finds nothing offered
    REQUIRE(rules.commander.ordered.empty());

    rules.commander.starportOffers = {unitTypeID::QUAD};
    rules.ticks(14);
    REQUIRE(rules.commander.ordered.empty());
    REQUIRE(rules.memory.getVar("starport_roll") == brains::ScriptValue{100}); // forgotten, the throttle of the rule aside
    rules.ticks(1);
    REQUIRE(rules.commander.ordered == std::vector<unitTypeID>{unitTypeID::QUAD});
}

TEST_CASE("Shipped skirmish rules - an order costs the roll even when the credits would allow more", "[ai][starport]")
{
    ShippedSkirmishRules rules;
    rules.blackboard.credits = 100000;
    rules.ticks(2);
    REQUIRE(rules.commander.ordered.size() == 1);
    rules.ticks(14);
    REQUIRE(rules.commander.ordered.size() == 1);
}

TEST_CASE("Shipped skirmish rules - the roll is made as soon as the starport accepts orders again", "[ai][starport]")
{
    ShippedSkirmishRules rules;
    rules.ticks(2);
    REQUIRE(rules.commander.ordered.size() == 1);
    rules.blackboard.starportOpen = false; // a frigate is on its way
    rules.ticks(20);
    REQUIRE(rules.commander.ordered.size() == 1);
    rules.blackboard.starportOpen = true; // the cooldown of the roll is over: it rolls at once
    rules.ticks(1);
    REQUIRE(rules.commander.ordered.size() == 2);
}

TEST_CASE("AI rules - pause(N) skips exactly the next N ticks, then the rules go on as before", "[ai][player]")
{
    PausedTraining rules("3");
    // tick 1 runs to the end, ticks 2 to 4 are the pause
    REQUIRE(rules.trainedPerTick(6) == std::vector<std::size_t>{1, 1, 1, 1, 2, 3});
}

TEST_CASE("AI rules - pause(0) skips no tick", "[ai][player]")
{
    PausedTraining rules("0");
    REQUIRE(rules.trainedPerTick(3) == std::vector<std::size_t>{1, 2, 3});
}

TEST_CASE("AI rules - pause(chance()) skips as many ticks as it rolled", "[ai][player]")
{
    PausedTraining lowest("chance(0, 24)");
    lowest.blackboard.randomResult = 0;
    REQUIRE(lowest.trainedPerTick(2) == std::vector<std::size_t>{1, 2});

    PausedTraining highest("chance(0, 24)");
    highest.blackboard.randomResult = 24;
    const std::vector<std::size_t> counts = highest.trainedPerTick(26);
    REQUIRE(counts[24] == 1); // tick 25, the last of the pause
    REQUIRE(counts[25] == 2);
}

TEST_CASE("AI rules - a pause also stops the rules about a worm", "[ai][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.cell = CellId{42};
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nstarted = 0\n"
        "[Rule: pause]\nWHEN started IS 0\nDO pause(2)\nPRIORITY 3\nCOOLDOWN 0\n"
        "[Rule: start]\nWHEN started IS 0\nDO SET started TO 1\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: wander]\nWHEN idle()\nDO move_to_random_sandworm_cell()\nPRIORITY 1\nCOOLDOWN 1\n"));

    tick(runner, blackboard, commander, 1, true, &memory);
    const std::size_t afterFirstTick = commander.moved.size();
    tick(runner, blackboard, commander, 2, true, &memory);
    REQUIRE(commander.moved.size() == afterFirstTick);
    tick(runner, blackboard, commander, 1, true, &memory);
    REQUIRE(commander.moved.size() == afterFirstTick + 1);
}

TEST_CASE("THROTTLE - a rule about a worm ignores it and keeps its COOLDOWN", "[ai][throttle][sandworm]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.cell = CellId{42};
    blackboard.randomResult = 2;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom("[Rule: wander]\nWHEN idle()\nDO move_to_random_sandworm_cell()\nPRIORITY 1\nCOOLDOWN 1\nTHROTTLE 5\n"));

    tick(runner, blackboard, commander, 3);
    CHECK(commander.moved.size() == 3);
}

TEST_CASE("AI rules - a new pause() is only possible once the pause is over", "[ai][player]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: pause]\nWHEN money() < 100\nDO pause(2)\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: train]\nWHEN money() < 100\nDO train_unit(TANK)\nPRIORITY 1\nCOOLDOWN 0\n"));

    // a pause that holds every tick: one tick of rules, two of pause, and so on
    tick(runner, blackboard, commander, 9, false, &memory);
    REQUIRE(commander.trained.size() == 3);
}

namespace {

// the dice give the prepared numbers in turn, then 0
struct DiceBlackboard : FakeBlackboard {
    mutable std::vector<int> rolls;
    mutable std::vector<int> asked; // the totals randomNumberBelow() was asked for

    int randomNumberBelow(int number) const override
    {
        asked.push_back(number);
        if (rolls.empty()) return 0;
        const int roll = rolls.front();
        rolls.erase(rolls.begin());
        return roll;
    }
};

brains::AIRule weightedRule(structureID structure, int priority, int weight, bool due = true)
{
    std::vector<brains::Condition> when;
    if (!due) {
        when.push_back(brains::Condition{brains::Comparison{brains::PlayerValue{brains::PlayerSensor::MONEY, {}},
                                                            brains::CompareOp::EQUAL, brains::ScriptValue{5}}});
    }
    brains::AIRule rule = buildRule(brains::RuleAction::BUILD_STRUCTURE, priority, std::move(when));
    rule.structure = structure;
    rule.weight = weight;
    return rule;
}

// the structure built in the first tick, with the dice giving the roll
std::optional<structureID> builtWithRoll(std::vector<brains::AIRule> rules, int roll)
{
    DiceBlackboard blackboard;
    blackboard.rolls = {roll};
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = std::move(rules)});
    tick(runner, blackboard, commander, 1);
    if (commander.built.empty()) return std::nullopt;
    return commander.built.front();
}

}

TEST_CASE("Weight rules - among rules of one priority the roll picks in proportion to the weights", "[ai][weight]")
{
    // A=50, B=10, C=20: a roll of 0..49 is A, 50..59 is B, 60..79 is C
    const auto rules = [] {
        return std::vector<brains::AIRule>{weightedRule(structureID::REFINERY, 1, 50), weightedRule(structureID::WINDTRAP, 1, 10),
                                           weightedRule(structureID::SILO, 1, 20)};
    };
    CHECK(builtWithRoll(rules(), 0) == structureID::REFINERY);
    CHECK(builtWithRoll(rules(), 49) == structureID::REFINERY);
    CHECK(builtWithRoll(rules(), 50) == structureID::WINDTRAP);
    CHECK(builtWithRoll(rules(), 59) == structureID::WINDTRAP);
    CHECK(builtWithRoll(rules(), 60) == structureID::SILO);
    CHECK(builtWithRoll(rules(), 79) == structureID::SILO);

    DiceBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = rules()});
    tick(runner, blackboard, commander, 1);
    REQUIRE_FALSE(blackboard.asked.empty());
    CHECK(blackboard.asked.front() == 80);
}

TEST_CASE("Weight rules - a rule that is not due takes no part in the roll", "[ai][weight]")
{
    // A is not due: whatever the roll, B goes
    for (const int roll : {0, 49, 50, 59}) {
        CHECK(builtWithRoll({weightedRule(structureID::REFINERY, 1, 50, false), weightedRule(structureID::WINDTRAP, 1, 10)}, roll) ==
              structureID::WINDTRAP);
    }
}

TEST_CASE("Weight rules - equal weights give every due rule the same chance", "[ai][weight]")
{
    // total 3: a roll of 0 is the first, 1 the second, 2 the third
    const auto rules = [] {
        return std::vector<brains::AIRule>{weightedRule(structureID::SILO, 1, 1), weightedRule(structureID::WINDTRAP, 1, 1),
                                           weightedRule(structureID::REFINERY, 1, 1)};
    };
    CHECK(builtWithRoll(rules(), 0) == structureID::SILO);
    CHECK(builtWithRoll(rules(), 1) == structureID::WINDTRAP);
    CHECK(builtWithRoll(rules(), 2) == structureID::REFINERY);
}

TEST_CASE("Weight rules - a single rule of its priority throws no dice", "[ai][weight]")
{
    DiceBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {weightedRule(structureID::SILO, 1, 1)}});
    tick(runner, blackboard, commander, 2);
    CHECK(commander.built == std::vector<structureID>{structureID::SILO, structureID::SILO});
    CHECK(blackboard.asked.empty());
}

TEST_CASE("Weight rules - the priority goes before the weight", "[ai][weight]")
{
    CHECK(builtWithRoll({weightedRule(structureID::SILO, 1, 100), weightedRule(structureID::WINDTRAP, 2, 1)}, 0) == structureID::WINDTRAP);
    CHECK(builtWithRoll({weightedRule(structureID::SILO, 1, 100), weightedRule(structureID::WINDTRAP, 2, 1, false)}, 0) == structureID::SILO);
}

TEST_CASE("Weight rules - a weighted rule that can not act hands the channel to the next one", "[ai][weight]")
{
    DiceBlackboard blackboard;
    blackboard.rolls = {0};
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {
        weightedRule(structureID::SILO, 1, 5), weightedRule(structureID::WINDTRAP, 1, 1)}});
    tick(runner, blackboard, commander, 1);
    CHECK(commander.built == std::vector<structureID>{structureID::SILO}); // the roll goes to SILO, which acts

    commander.canBuild = false;
    commander.built.clear();
    tick(runner, blackboard, commander, 1);
    CHECK(commander.built.empty()); // both tried, neither can build
}

namespace {

brains::Weight sumOf(std::vector<brains::WeightTerm> terms)
{
    brains::Weight weight;
    weight.terms = std::move(terms);
    return weight;
}

brains::PlayerValue countUnit(unitTypeID type)
{
    return brains::PlayerValue{brains::PlayerSensor::COUNT_UNIT, type};
}

// the total of the weights the dice were asked for, with two rules of the given weights and 2 trikes
int totalOf(const brains::Weight& first)
{
    DiceBlackboard blackboard;
    blackboard.units[unitTypeID::TRIKE] = 2;
    FakeCommander commander;
    brains::AIRule a = weightedRule(structureID::SILO, 1, 1);
    a.weight = first;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {a, weightedRule(structureID::WINDTRAP, 1, 10)}});
    tick(runner, blackboard, commander, 1);
    return blackboard.asked.empty() ? -1 : blackboard.asked.front();
}

}

TEST_CASE("Weight rules - a WEIGHT with a sum is worked out from the player every tick", "[ai][weight]")
{
    // 20 + 5 * count_unit(TRIKE), with 2 trikes: 30, plus the 10 of the other rule
    CHECK(totalOf(sumOf({{false, {brains::ScriptValue{20}}}, {false, {brains::ScriptValue{5}, countUnit(unitTypeID::TRIKE)}}})) == 40);
    // 15 - 5 * 2: 5
    CHECK(totalOf(sumOf({{false, {brains::ScriptValue{15}}}, {true, {brains::ScriptValue{5}, countUnit(unitTypeID::TRIKE)}}})) == 15);
}

TEST_CASE("Weight rules - a WEIGHT is limited to 1 up to and including 100", "[ai][weight]")
{
    CHECK(totalOf(sumOf({{false, {brains::ScriptValue{1}}}, {true, {brains::ScriptValue{50}}}})) == 11); // below 1: 1
    CHECK(totalOf(brains::Weight{0}) == 11);
    CHECK(totalOf(sumOf({{false, {brains::ScriptValue{60}}}, {false, {brains::ScriptValue{60}}}})) == 110); // above 100: 100
}

TEST_CASE("Build rules - cancel_structure() goes when the placement is blocked and takes the construction channel", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.placementBlocked = true;
    FakeCommander commander;
    brains::AIRule cancel = buildRule(brains::RuleAction::CANCEL_STRUCTURE, 2, {brains::Condition{brains::Comparison{
        brains::PlayerValue{brains::PlayerSensor::PLACEMENT_BLOCKED}, brains::CompareOp::EQUAL, brains::ScriptValue{1}}}});
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {cancel, buildRule(brains::RuleAction::PLACE_STRUCTURE, 1)}});

    tick(runner, blackboard, commander, 1);
    CHECK(commander.cancelled == 1);
    CHECK(commander.placed == 0); // the channel was used

    blackboard.placementBlocked = false;
    tick(runner, blackboard, commander, 1);
    CHECK(commander.cancelled == 1);
    CHECK(commander.placed == 1);
}

TEST_CASE("Build rules - place_new_structure() hands its structure to the commander and takes the construction channel", "[ai][build]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRule place = buildRule(brains::RuleAction::PLACE_NEW_STRUCTURE, 2);
    place.structure = structureID::WINDTRAP;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {place, buildRule(brains::RuleAction::PLACE_STRUCTURE, 1)}});

    tick(runner, blackboard, commander, 1);
    CHECK(commander.placedNew == std::vector<structureID>{structureID::WINDTRAP});
    CHECK(commander.placed == 0);

    commander.canDo = false; // nothing placed: the channel stays free for the next rule
    tick(runner, blackboard, commander, 1);
    CHECK(commander.placedNew.size() == 1);
}

TEST_CASE("AI rules - the comparison operators < > and IS hold as they read", "[ai][compare]")
{
    // money() is 1500: each rule sets its own variable when its comparison holds
    const std::vector<std::pair<std::string, bool>> comparisons{
        {"money() < 1500", false}, {"money() < 1501", true}, {"money() > 1500", false}, {"money() > 1499", true},
        {"1501 > money()", true},  {"1500 > money()", false}, {"money() IS 1500", true},
    };
    const std::filesystem::path path = std::filesystem::temp_directory_path() / "d2tm_test_compare_rules.brn";
    {
        std::ofstream file(path);
        file << "[Meta]\nname = \"Compare\"\n[StateVariables]\n";
        for (std::size_t i = 0; i < comparisons.size(); i++) {
            file << "v" << i << " = 0\n";
        }
        for (std::size_t i = 0; i < comparisons.size(); i++) {
            file << "[Rule: r" << i << "]\nWHEN " << comparisons[i].first << "\nDO SET v" << i << " TO 1\nPRIORITY 1\nCOOLDOWN 0\n";
        }
    }
    brains::AIRuleSet rules;
    std::vector<std::string> errors;
    const bool loaded = AIRulesLoader().load(path.string(), rules, errors);
    std::filesystem::remove(path);
    REQUIRE(errors == std::vector<std::string>{});
    REQUIRE(loaded);

    FakeBlackboard blackboard;
    blackboard.credits = 1500;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rules);
    tick(runner, blackboard, commander, 1, true, &memory);

    for (std::size_t i = 0; i < comparisons.size(); i++) {
        INFO(comparisons[i].first);
        CHECK(memory.getVar("v" + std::to_string(i)) == brains::ScriptValue{comparisons[i].second ? 1 : 0});
    }
}

TEST_CASE("Snapshot - a rule about worms counts down, and shows when it matched and fired", "[ai][snapshot]")
{
    using brains::AIRule;
    using brains::RuleAction;
    using brains::RuleCondition;
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    FakeCommander commander;
    AIRule hunt{.name = "Hunt", .when = {{RuleCondition::UNIT_WITHIN}}, .action = RuleAction::ATTACK_UNIT,
                .priority = brains::RulePriority{5}, .cooldown = brains::BrainTicks{3}};
    hunt.unitRange = brains::Cells{4};
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "Test Brain", .rules = {hunt}});

    tick(runner, blackboard, commander, 1);
    brains::ScriptMemory memory;
    brains::RunnerSnapshot snapshot = runner.snapshot(memory);
    REQUIRE(snapshot.brainName == "Test Brain");
    REQUIRE(snapshot.rules.size() == 1);
    CHECK(snapshot.rules[0].name == "Hunt");
    CHECK(snapshot.rules[0].priority == 5);
    CHECK(snapshot.rules[0].action == RuleAction::ATTACK_UNIT);
    CHECK_FALSE(snapshot.rules[0].gameRule);
    CHECK(snapshot.rules[0].cooldown == 3);
    CHECK(snapshot.rules[0].left == 2);
    CHECK_FALSE(snapshot.rules[0].fired);

    // due, but nothing is near
    tick(runner, blackboard, commander, 2);
    snapshot = runner.snapshot(memory);
    CHECK(snapshot.rules[0].left == 3);
    CHECK_FALSE(snapshot.rules[0].when);
    CHECK_FALSE(snapshot.rules[0].fired);

    blackboard.prey = UnitId{9};
    tick(runner, blackboard, commander, 3);
    snapshot = runner.snapshot(memory);
    CHECK(snapshot.rules[0].when);
    CHECK(snapshot.rules[0].fired);
    CHECK(commander.attacked.size() == 1);

    // the next tick it is not due: fired is only true for the tick it happened in, the last answer to when stays
    tick(runner, blackboard, commander, 1);
    snapshot = runner.snapshot(memory);
    CHECK(snapshot.rules[0].when);
    CHECK_FALSE(snapshot.rules[0].fired);
    CHECK(snapshot.rules[0].left == 2);
}

TEST_CASE("Snapshot - a game rule that lost its channel or could not act says why", "[ai][snapshot]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {
        buildRule(brains::RuleAction::PLACE_STRUCTURE, 1),
        buildRule(brains::RuleAction::BUILD_STRUCTURE, 2),
        buildRule(brains::RuleAction::TRAIN_UNIT, 0),
    }});

    tick(runner, blackboard, commander, 1);
    brains::ScriptMemory memory;
    brains::RunnerSnapshot snapshot = runner.snapshot(memory);
    REQUIRE(snapshot.rules.size() == 3);
    // highest priority first
    CHECK(snapshot.rules[0].action == brains::RuleAction::BUILD_STRUCTURE);
    CHECK(snapshot.rules[0].gameRule);
    CHECK(snapshot.rules[0].when);
    CHECK(snapshot.rules[0].fired);
    CHECK(snapshot.rules[1].action == brains::RuleAction::PLACE_STRUCTURE);
    CHECK_FALSE(snapshot.rules[1].fired);
    CHECK(snapshot.rules[1].blocked == brains::RuleBlock::CHANNEL);
    CHECK(snapshot.rules[2].fired); // production is another channel

    commander.canBuild = false;
    commander.canDo = false;
    tick(runner, blackboard, commander, 1);
    snapshot = runner.snapshot(memory);
    CHECK_FALSE(snapshot.rules[0].fired);
    CHECK(snapshot.rules[0].blocked == brains::RuleBlock::COMMANDER);
    CHECK(snapshot.rules[1].blocked == brains::RuleBlock::COMMANDER);
}

TEST_CASE("Snapshot - the pause shows, and the variables are listed", "[ai][snapshot]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRule pause = buildRule(brains::RuleAction::PAUSE, 1);
    pause.pauseTicks = brains::ScriptValue{3};
    brains::AIRuleRunner runner(brains::AIRuleSet{.name = "test", .rules = {pause}});
    brains::ScriptMemory memory;
    memory.setVar("b", brains::ScriptValue{2});
    memory.setVar("a", brains::ScriptValue{1});

    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(runner.snapshot(memory).pausedTicks == 3);
    CHECK(runner.snapshot(memory).rules[0].fired);

    tick(runner, blackboard, commander, 1, true, &memory);
    CHECK(runner.snapshot(memory).pausedTicks == 2);
    CHECK_FALSE(runner.snapshot(memory).rules[0].fired);

    CHECK(runner.snapshot(memory).vars == std::vector<std::pair<std::string, int>>{{"a", 1}, {"b", 2}});
}

TEST_CASE("AI rules - SET takes arithmetic of numbers, variables and functions", "[ai][arithmetic]")
{
    FakeBlackboard blackboard;
    blackboard.credits = 1000;
    blackboard.structures[structureID::REFINERY] = 2;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nscore = 10\nflat = 0\nfirst = 0\nbracket = 0\nminus = 0\ncopy = 0\n"
        "[Rule: a]\nWHEN money() > 0\nDO SET score TO score + 5\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: b]\nWHEN money() > 0\nDO SET flat TO 1 + 2 * count_building(REFINERY) - 3\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: c]\nWHEN money() > 0\nDO SET bracket TO (1 + 2) * (count_building(REFINERY) + 1)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: d]\nWHEN money() > 0\nDO SET minus TO 10 - 2 - 3\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: e]\nWHEN money() > 0\nDO SET copy TO score\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1, false, &memory);
    CHECK(memory.getVar("score") == brains::ScriptValue{15});
    CHECK(memory.getVar("flat") == brains::ScriptValue{2}); // * goes before + and -
    CHECK(memory.getVar("bracket") == brains::ScriptValue{9});
    CHECK(memory.getVar("minus") == brains::ScriptValue{5}); // from left to right
    CHECK(memory.getVar("copy").has_value());

    tick(runner, blackboard, commander, 2, false, &memory);
    CHECK(memory.getVar("score") == brains::ScriptValue{25});
}

TEST_CASE("AI rules - a comparison can have arithmetic on both sides", "[ai][arithmetic]")
{
    FakeBlackboard blackboard;
    blackboard.credits = 800;
    blackboard.structures[structureID::REFINERY] = 2;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nrich = 0\nbracket = 0\ngroup = 0\nnot_group = 0\nvariable = 0\nlimit = 3\n"
        "[Rule: a]\nWHEN money() < count_building(REFINERY) * 500\nDO SET rich TO 1\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: b]\nWHEN (money() + 200) IS count_building(REFINERY) * 500 AND (money() - 1) IS 799\nDO SET bracket TO 1\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: c]\nWHEN (money() < 1 AND money() > 0)\nDO SET group TO 1\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: d]\nWHEN NOT (money() < 1 AND money() > 0)\nDO SET not_group TO 1\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: e]\nWHEN limit * 100 < money()\nDO SET variable TO 1\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1, false, &memory);
    CHECK(memory.getVar("rich") == brains::ScriptValue{1});
    CHECK(memory.getVar("bracket") == brains::ScriptValue{1});
    CHECK(memory.getVar("group") == brains::ScriptValue{0});
    CHECK(memory.getVar("not_group") == brains::ScriptValue{1});
    CHECK(memory.getVar("variable") == brains::ScriptValue{1});
}

TEST_CASE("AI rules - arithmetic that does not fit an int is cut off", "[ai][arithmetic]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nbig = 0\nsmall = 0\n"
        "[Rule: a]\nWHEN big IS 0\nDO SET big TO 100000 * 100000\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: b]\nWHEN small IS 0\nDO SET small TO 0 - 100000 * 100000 - 5\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1, false, &memory);
    CHECK(memory.getVar("big") == brains::ScriptValue{std::numeric_limits<int>::max()});
    CHECK(memory.getVar("small") == brains::ScriptValue{std::numeric_limits<int>::min()});
}

TEST_CASE("Scout rules - scout() is retried every tick until it gives an order, then waits for its cooldown", "[ai][scout]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: scout]\nWHEN 0 < money()\nDO scout()\nPRIORITY 1\nCOOLDOWN 10\n"));
    blackboard.credits = 500;

    // tried every tick as long as there is no order to give
    tick(runner, blackboard, commander, 12);
    REQUIRE(commander.scoutCalls == 12);

    commander.canScout = true;
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.scoutCalls == 13);

    tick(runner, blackboard, commander, 10); // the cooldown
    REQUIRE(commander.scoutCalls == 13);
    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.scoutCalls == 14);
}

TEST_CASE("Reservation rules - reserve_money() passes an amount, a variable or an item, and reserved_money() is read", "[ai][reserve]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nwanted = 700\n"
        "[Rule: amount]\nWHEN reserved_money() < 100\nDO reserve_money(wanted)\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: item]\nWHEN 99 < reserved_money()\nDO reserve_money(PALACE)\nPRIORITY 1\nCOOLDOWN 0\n"));

    brains::ScriptMemory memory;
    memory.setVar("wanted", brains::ScriptValue{700});
    tick(runner, blackboard, commander, 1, true, &memory);
    REQUIRE(commander.reservedAmounts == std::vector<int>{700});
    REQUIRE(commander.reservedItems.empty());

    blackboard.reserved = 700;
    tick(runner, blackboard, commander, 1, true, &memory);
    REQUIRE(commander.reservedAmounts.size() == 1);
    REQUIRE(commander.reservedItems == std::vector<brains::BuildItem>{structureID::PALACE});
}

TEST_CASE("CreditReservation - others may only spend what is left over, the reserved item may spend all", "[ai][reserve]")
{
    brains::CreditReservation reservation;
    CHECK(reservation.allows(100, 100));

    reservation.reserve(structureID::PALACE, 1000);
    CHECK(reservation.amount() == 1000);
    CHECK(reservation.allows(1300, 300, unitTypeID::TRIKE));
    CHECK_FALSE(reservation.allows(1200, 300, unitTypeID::TRIKE));
    CHECK_FALSE(reservation.allows(1200, 300));
    CHECK(reservation.allows(1000, 1000, structureID::PALACE));

    reservation.onStarted(unitTypeID::TRIKE);
    CHECK(reservation.amount() == 1000);
    reservation.onStarted(structureID::PALACE);
    CHECK(reservation.amount() == 0);

    reservation.reserve(500);
    reservation.onStarted(structureID::PALACE);
    CHECK(reservation.amount() == 500);
}

TEST_CASE("Defence rules - the words pass their numbers and squad to the commander", "[ai][rules]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nthreat_cell = 42\n"
        "[Rule: rate]\nWHEN money() < 1000000\nDO set_repair_rate(200)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: repair]\nWHEN money() < 1000000\nDO repair_structure(75)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: recall]\nWHEN money() < 1000000\nDO recall_damaged_units(35)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: threat]\nWHEN money() < 1000000\nDO send_to_threat(threat_cell, 4)\nSQUAD 2\nPRIORITY 1\nCOOLDOWN 0\n"));

    brains::ScriptMemory memory;
    memory.setVar("threat_cell", brains::ScriptValue{42});
    tick(runner, blackboard, commander, 1, true, &memory);

    CHECK(commander.repairs == std::vector<int>{75});
    CHECK(commander.repairRates == std::vector<int>{200});
    REQUIRE(commander.recalls.size() == 1);
    CHECK(commander.recalls[0].first == 35);
    CHECK_FALSE(commander.recalls[0].second.has_value());
    REQUIRE(commander.threats.size() == 1);
    CHECK(commander.threats[0] == std::tuple{CellId{42}, 4, std::optional<brains::SquadId>{brains::SquadId{2}}});
}

TEST_CASE("load_rules() - the rules of the file are added, the running rules and variables stay as they are", "[ai][loadrules]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    commander.files["pack.brn"] = rulesFrom(
        "[StateVariables]\nloaded = 0\nextra = 0\n"
        "[Rule: Mark]\nWHEN loaded IS 0\nDO SET loaded TO 1\nPRIORITY 9\nCOOLDOWN 0\n"
        "[Rule: Extra]\nWHEN loaded IS 1\nDO SET extra TO extra + 1\nPRIORITY 1\nCOOLDOWN 0\n");
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nloaded = 0\nold_runs = 0\n"
        "[Rule: Load]\nWHEN loaded IS 0\nDO load_rules(\"pack.brn\")\nPRIORITY 5\nCOOLDOWN 0\n"
        "[Rule: Old]\nWHEN old_runs < 100\nDO SET old_runs TO old_runs + 1\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(commander.filesAsked == std::vector<std::string>{"pack.brn"});
    REQUIRE(runner.snapshot(memory).rules.size() == 4);
    REQUIRE(memory.getVar("old_runs") == brains::ScriptValue{1});

    // Mark (higher PRIORITY than Load) switches the guard of Load off, Extra starts counting, Old did not lose a tick
    tick(runner, blackboard, commander, 3, false, &memory);
    REQUIRE(commander.filesAsked.size() == 1);
    REQUIRE(memory.getVar("loaded") == brains::ScriptValue{1});
    REQUIRE(memory.getVar("extra") == brains::ScriptValue{3});
    REQUIRE(memory.getVar("old_runs") == brains::ScriptValue{4});
}

TEST_CASE("load_rules() - a rule with the name of a running rule replaces it, in its place of the priority order", "[ai][loadrules]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    commander.files["pack.brn"] = rulesFrom(
        "[StateVariables]\nloaded = 0\nwho = 0\n"
        "[Rule: Who]\nWHEN loaded IS 1\nDO SET who TO 2\nPRIORITY 9\nCOOLDOWN 1\n");
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nloaded = 0\nwho = 0\n"
        "[Rule: Load]\nWHEN loaded IS 0\nDO load_rules(\"pack.brn\")\nPRIORITY 5\nCOOLDOWN 1\n"
        "[Rule: Mark]\nWHEN loaded IS 0\nDO SET loaded TO 1\nPRIORITY 4\nCOOLDOWN 1\n"
        "[Rule: Who]\nWHEN loaded IS 1\nDO SET who TO 1\nPRIORITY 1\nCOOLDOWN 1\n"));

    tick(runner, blackboard, commander, 1, false, &memory);
    const brains::RunnerSnapshot snapshot = runner.snapshot(memory);
    REQUIRE(snapshot.rules.size() == 3); // replaced, not added
    REQUIRE(snapshot.rules[0].name == "Who"); // priority 9 now goes first
    REQUIRE(snapshot.rules[0].priority == 9);

    tick(runner, blackboard, commander, 2, false, &memory);
    REQUIRE(memory.getVar("who") == brains::ScriptValue{2});
}

TEST_CASE("load_rules() - a file that can not be used changes nothing and is asked for again only after a wait", "[ai][loadrules]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nloaded = 0\n"
        "[Rule: Load]\nWHEN loaded IS 0\nDO load_rules(\"missing.brn\")\nPRIORITY 5\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(commander.filesAsked.size() == 1);
    REQUIRE(runner.snapshot(memory).rules.size() == 1);

    tick(runner, blackboard, commander, brains::AIRuleRunner::LOAD_RETRY_TICKS - 1, false, &memory);
    REQUIRE(commander.filesAsked.size() == 1);

    // the modder fixed the file in the meantime
    commander.files["missing.brn"] = rulesFrom("[Rule: Fixed]\nWHEN loaded IS 1\nDO SET loaded TO 0\nPRIORITY 1\nCOOLDOWN 1\n[StateVariables]\nloaded = 0\n");
    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(commander.filesAsked.size() == 2);
    REQUIRE(runner.snapshot(memory).rules.size() == 2);
}

TEST_CASE("load_rules() - many rules added in the middle of a tick do not disturb that tick", "[ai][loadrules]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    std::string pack = "[StateVariables]\nloaded = 0\nhits = 0\n";
    for (int i = 0; i < 50; i++) {
        pack += std::format("[Rule: Added{}]\nWHEN loaded IS 1\nDO SET hits TO hits + 1\nPRIORITY {}\nCOOLDOWN 1\n", i, i % 7);
    }
    commander.files["pack.brn"] = rulesFrom(pack);
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nloaded = 0\nhits = 0\n"
        "[Rule: Load]\nWHEN loaded IS 0\nDO load_rules(\"pack.brn\")\nPRIORITY 9\nCOOLDOWN 1\n"
        "[Rule: Mark]\nWHEN loaded IS 0\nDO SET loaded TO 1\nPRIORITY 1\nCOOLDOWN 1\n"));

    // Mark still runs after Load in the same tick; the added rules wait for the next tick
    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(memory.getVar("loaded") == brains::ScriptValue{1});
    REQUIRE(memory.getVar("hits") == brains::ScriptValue{0});
    const brains::RunnerSnapshot snapshot = runner.snapshot(memory);
    REQUIRE(snapshot.rules.size() == 52);
    REQUIRE(std::ranges::is_sorted(snapshot.rules, std::ranges::greater{}, &brains::RuleSnapshot::priority));

    tick(runner, blackboard, commander, 1, false, &memory);
    REQUIRE(memory.getVar("hits") == brains::ScriptValue{50});
}

TEST_CASE("Scout rules - scout() passes on the unit of the rule, or none", "[ai][scout]")
{
    FakeBlackboard blackboard;
    blackboard.credits = 1;
    FakeCommander commander;
    commander.canScout = true;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: named]\nWHEN 0 < money()\nDO scout(DEVASTATOR)\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: default]\nWHEN 0 < money()\nDO scout()\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1);

    CHECK(commander.scoutedWith == std::vector<std::optional<unitTypeID>>{unitTypeID::DEVASTATOR, std::nullopt});
}

namespace {

// one computer player of a campaign scenario file, with the structures it starts with
struct CampaignStart {
    std::string scenario;
    houseID house;
    int mission;
    std::map<structureID, int> structures;
};

std::vector<CampaignStart> campaignStarts()
{
    const std::map<std::string, houseID> houses = {{"Atreides", houseID::ATREIDES}, {"Harkonnen", houseID::HARKONNEN},
                                                   {"Ordos", houseID::ORDOS}, {"Sardaukar", houseID::SARDAUKAR}};
    const std::map<std::string, structureID> names = {
        {"Const Yard", structureID::CONSTYARD}, {"Windtrap", structureID::WINDTRAP}, {"Refinery", structureID::REFINERY},
        {"Spice Silo", structureID::SILO}, {"Barracks", structureID::BARRACKS}, {"WOR", structureID::WOR},
        {"Outpost", structureID::RADAR}, {"Light Fctry", structureID::LIGHTFACTORY}, {"Heavy Fctry", structureID::HEAVYFACTORY},
        {"Hi-Tech", structureID::HIGHTECH}, {"Palace", structureID::PALACE}, {"Turret", structureID::TURRET},
        {"R-Turret", structureID::RTURRET}, {"Repair", structureID::REPAIR}, {"IX", structureID::IX}};

    std::vector<CampaignStart> starts;
    const std::filesystem::path maps = std::filesystem::path(D2TM_SOURCE_DIR) / "resources/bin/campaign/maps";
    // the human player can not be Sardaukar, so there are no scenario files where it is
    for (const auto &[playerLetter, humanHouse] : {std::pair{'a', "Atreides"}, std::pair{'h', "Harkonnen"}, std::pair{'o', "Ordos"}}) {
        for (int region = 1; region <= 22; region++) {
            // not std::format: it makes the Ubuntu coverage job fail on a libstdc++ header
            const std::string number = std::to_string(region);
            const std::string scenario = std::string("scen") + playerLetter + std::string(3 - number.size(), '0') + number + ".ini";
            std::ifstream file(maps / scenario);
            REQUIRE(file);
            const int mission = getTechLevelByRegion(region); // as ScenarioLoader does

            std::map<std::string, std::map<structureID, int>> perHouse;
            bool inStructures = false;
            for (std::string line; std::getline(file, line);) {
                if (line.starts_with('[')) inStructures = line.starts_with("[STRUCTURES]");
                if (!inStructures || !line.starts_with("ID")) continue;
                INFO(scenario << " " << line);
                const auto equals = line.find('=');
                const auto houseEnd = line.find(',', equals);
                REQUIRE(equals != std::string::npos);
                REQUIRE(houseEnd != std::string::npos);
                const auto house = equals + 1;
                const auto name = houseEnd + 1;
                const std::string structure = line.substr(name, line.find(',', name) - name);
                REQUIRE(names.contains(structure));
                perHouse[line.substr(house, name - house - 1)][names.at(structure)]++;
            }
            for (const auto &[house, structures] : perHouse) {
                if (house == humanHouse) continue;
                starts.push_back({scenario, houses.at(house), mission, structures});
            }
        }
    }
    REQUIRE_FALSE(starts.empty());
    return starts;
}

// a player with these structures and all the credits it needs, offered what its campaign tech tree offers
FakeBlackboard blackboardFor(const CampaignStart &start)
{
    TechTree techTree;
    std::vector<std::string> errors;
    REQUIRE(TechTreeLoader().load(std::string(D2TM_SOURCE_DIR) + "/resources/bin/ini/techtree/" + campaignHouseName(start.house) + "Campaign.ini",
                                  techTree, errors));

    PlayerTechState state;
    state.setTechLevel(start.mission);
    FakeBlackboard blackboard;
    blackboard.mission = start.mission;
    blackboard.time = AFTER_QUIET_START;
    blackboard.credits = 100000;
    blackboard.structures = start.structures;
    blackboard.yardIdle = true;
    for (const auto &[structure, count] : start.structures) {
        state.onBuildingConstructed(structure);
        blackboard.idleFactories.insert(structure);
    }
    for (const TechNode &node : techTree.getNodes()) {
        if (!techTree.canProduce(node, state)) continue;
        if (node.category == NodeCategory::STRUCTURE) {
            blackboard.buildableStructures.insert(node.structureType);
            blackboard.affordableStructures.insert(node.structureType);
        } else if (node.category == NodeCategory::UNIT) {
            blackboard.buildableUnits.insert(node.unitType);
            blackboard.affordableUnits.insert(node.unitType);
        }
    }
    return blackboard;
}

bool canTrainAttackers(const FakeBlackboard &blackboard)
{
    return std::ranges::any_of(blackboard.buildableUnits, [](unitTypeID type) {
        return type != unitTypeID::HARVESTER && type != unitTypeID::CARRYALL && type != unitTypeID::MCV;
    });
}

}

TEST_CASE("Shipped campaign rules - every structure a computer player starts with is rebuilt when lost", "[ai][build]")
{
    for (const CampaignStart &start : campaignStarts()) {
        for (const auto &[structure, count] : start.structures) {
            if (structure == structureID::CONSTYARD) continue; // it is the yard that rebuilds
            INFO(start.scenario << " " << campaignHouseName(start.house) << " structure " << static_cast<int>(structure));
            FakeBlackboard blackboard = blackboardFor(start);
            blackboard.lost = {{structure, 1}};
            FakeCommander commander;
            canLoadAwakeRules(commander);
            brains::AIRuleRunner runner = campaignRunner(start.house);

            tick(runner, blackboard, commander, 2); // the first loads the rebuild rules

            REQUIRE(commander.built == std::vector<structureID>{structure});
        }
    }
}

TEST_CASE("Shipped campaign rules - every computer player that can train an army sends it at the enemy", "[ai][squad]")
{
    for (const CampaignStart &start : campaignStarts()) {
        FakeBlackboard blackboard = blackboardFor(start);
        if (!canTrainAttackers(blackboard)) continue;
        // the lowest and the highest rolls of chance()
        for (const bool highestRolls : {false, true}) {
            INFO(start.scenario << " " << campaignHouseName(start.house) << " highest rolls " << highestRolls);
            FakeBlackboard player = blackboard;
            player.highestRolls = highestRolls;
            player.enemyDetected = true;
            FakeCommander commander;
            brains::AIRuleRunner runner = campaignRunner(start.house);
            brains::ScriptMemory memory;
            std::size_t trained = 0;
            std::size_t assigned = 0;

            for (int i = 0; i < 2000 && commander.moved_squads.empty(); i++) {
                runner.think(player, memory, commander, false);
                // trained units arrive at once, and go where the rules put them
                for (; trained < commander.trained.size(); trained++) {
                    player.units[commander.trained[trained]]++;
                    player.unassignedUnits[commander.trained[trained]]++;
                    player.idleUnits[commander.trained[trained]]++;
                }
                for (; assigned < commander.assigned.size(); assigned++) {
                    const auto &[squad, type] = commander.assigned[assigned];
                    player.unassignedUnits[type]--;
                    player.idleUnits[type]--;
                    player.squadUnits[{squad, type}]++;
                    player.squadSizes[squad]++;
                }
                for (const brains::SquadId squad : commander.selected) {
                    player.squadTargets.insert(squad);
                }
            }

            REQUIRE_FALSE(commander.moved_squads.empty());
        }
    }
}

TEST_CASE("Shipped campaign rules - every computer player that can train a scout does so", "[ai][build]")
{
    const std::vector<unitTypeID> scouts = {unitTypeID::TRIKE, unitTypeID::RAIDER, unitTypeID::QUAD,
                                            unitTypeID::SOLDIER, unitTypeID::TROOPER};
    for (const CampaignStart &start : campaignStarts()) {
        const FakeBlackboard blackboard = blackboardFor(start);
        if (std::ranges::none_of(scouts, [&](unitTypeID type) { return blackboard.buildableUnits.contains(type); })) continue;
        INFO(start.scenario << " " << campaignHouseName(start.house));
        FakeCommander commander;
        brains::AIRuleRunner runner = campaignRunner(start.house);

        tick(runner, blackboard, commander, 1);

        REQUIRE(std::ranges::any_of(commander.trained, [&](unitTypeID type) { return std::ranges::contains(scouts, type); }));
    }
}

TEST_CASE("Snapshot - money, reserved money and the game values the rules use", "[ai][brain]")
{
    const brains::AIRuleSet rules = rulesFrom(
        "[Rule: Scout]\n"
        "WHEN count_unit(TRIKE) < 2 AND squad_size(1, TRIKE) < 1 AND chance(1, 100) > 0\n"
        "DO train_unit(TRIKE)\n"
        "PRIORITY 1\n"
        "COOLDOWN 1\n");
    FakeBlackboard blackboard;
    blackboard.credits = 900;
    const brains::AIRuleRunner runner(rules);

    const brains::RunnerSnapshot snapshot = runner.snapshot(brains::ScriptMemory{}, &blackboard);

    // chance() is not asked: it would draw a random number
    const std::vector<std::pair<std::string, int>> expected = {
        {"money()", 900}, {"reserved_money()", 0}, {"count_unit(TRIKE)", 0}, {"squad_size(1, TRIKE)", 0}};
    REQUIRE(snapshot.reads == expected);
    REQUIRE(runner.snapshot(brains::ScriptMemory{}).reads.empty());
}

namespace {

// the rules of a whole skirmish game; every roll is the lowest and the start pause is over
struct ShippedSkirmishBrainRules {
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner;

    explicit ShippedSkirmishBrainRules(const std::string &file = "SkirmishRulesAtreides.brn")
        : runner(shippedRules(file))
    {
        blackboard.yardIdle = true;
        blackboard.credits = 800;
        blackboard.power = 100;
        blackboard.structures[structureID::CONSTYARD] = 1;
        blackboard.buildableStructures = {structureID::WINDTRAP, structureID::REFINERY, structureID::LIGHTFACTORY,
                                          structureID::RADAR, structureID::HEAVYFACTORY};
        blackboard.drains = {{structureID::REFINERY, 30}, {structureID::LIGHTFACTORY, 20}, {structureID::RADAR, 30},
                             {structureID::HEAVYFACTORY, 30}, {structureID::PALACE, 80}};
        ticks(1);
        commander.built.clear();
    }

    void ticks(int times) { tick(runner, blackboard, commander, times, false, &memory); }
};

}

TEST_CASE("Shipped skirmish brain rules - a base starts with a refinery", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.ticks(1);
    REQUIRE_FALSE(rules.commander.built.empty());
    REQUIRE(rules.commander.built.front() == structureID::REFINERY);
}

TEST_CASE("Shipped skirmish brain rules - short on power, a windtrap goes first", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.power = 0;
    rules.ticks(1);
    REQUIRE_FALSE(rules.commander.built.empty());
    REQUIRE(rules.commander.built.front() == structureID::WINDTRAP);
}

TEST_CASE("Shipped skirmish brain rules - a windtrap is built when the power does not cover what the player can build", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.power = 30;
    rules.ticks(1);
    REQUIRE_FALSE(std::ranges::contains(rules.commander.built, structureID::WINDTRAP));

    rules.blackboard.power = 29; // the refinery drains 30
    rules.ticks(1);
    REQUIRE(std::ranges::contains(rules.commander.built, structureID::WINDTRAP));
}

TEST_CASE("Shipped skirmish brain rules - a palace asks for a power margin of 80", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.buildableStructures.insert(structureID::PALACE);
    rules.blackboard.power = 80;
    rules.ticks(1);
    REQUIRE_FALSE(std::ranges::contains(rules.commander.built, structureID::WINDTRAP));

    rules.blackboard.power = 79;
    rules.ticks(1);
    REQUIRE(std::ranges::contains(rules.commander.built, structureID::WINDTRAP));
}

TEST_CASE("Shipped skirmish brain rules - above 1500 and 2500 credits waves get a bigger bonus", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    for (const auto &[credits, bonus] : {std::pair{1500, 0}, std::pair{1501, 1}, std::pair{2501, 2}, std::pair{800, 0}}) {
        rules.blackboard.credits = credits;
        rules.ticks(1);
        REQUIRE(rules.memory.getVar("money_bonus") == brains::ScriptValue{bonus});
    }
}

TEST_CASE("Shipped skirmish brain rules - extra units come after three minutes, when money is not short", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.time = 1800;
    rules.ticks(300);
    REQUIRE(rules.commander.trained.empty());

    rules.blackboard.time = 1801;
    rules.ticks(300);
    REQUIRE(std::ranges::contains(rules.commander.trained, unitTypeID::SIEGETANK));
}

TEST_CASE("Shipped skirmish brain rules - the light factory follows two refineries", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.structures[structureID::REFINERY] = 2;
    rules.blackboard.storage = 10;
    rules.ticks(1);
    REQUIRE_FALSE(rules.commander.built.empty());
    REQUIRE(rules.commander.built.front() == structureID::LIGHTFACTORY);
}

TEST_CASE("Shipped skirmish brain rules - a structure without room is cancelled", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.ticks(1);
    REQUIRE(rules.commander.cancelled == 0);

    rules.blackboard.placementBlocked = true;
    rules.ticks(1);
    REQUIRE(rules.commander.cancelled == 1);
}

TEST_CASE("Shipped skirmish brain rules - a lucky roll orders from the starport", "[ai][skirmish][starport]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.starportOpen = true;
    rules.blackboard.credits = 1500;
    rules.commander.starportOffers = {unitTypeID::LAUNCHER, unitTypeID::QUAD};
    rules.ticks(15); // the roll comes every 15 ticks
    REQUIRE(rules.commander.ordered == std::vector<unitTypeID>{unitTypeID::LAUNCHER});
}

TEST_CASE("Shipped skirmish brain rules - a complete wave is sent to the enemy", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.enemyDetected = true;
    rules.blackboard.buildableUnits = {unitTypeID::SIEGETANK};
    rules.blackboard.idleFactories = {structureID::HEAVYFACTORY};

    rules.ticks(15); // a wave starts after a delay of at least 10 ticks
    REQUIRE(std::ranges::contains(rules.commander.trained, unitTypeID::SIEGETANK));
    REQUIRE(rules.commander.selected.empty());

    for (int number = 1; number <= 4; number++) {
        const brains::SquadId wave{number};
        rules.blackboard.squadSizes[wave] = 1;
        rules.blackboard.squadUnits[{wave, unitTypeID::SIEGETANK}] = 1;
    }
    rules.ticks(1);
    REQUIRE(rules.commander.selected.size() == 4);
}

TEST_CASE("Shipped skirmish brain rules - scouting goes on until the enemy base is found", "[ai][skirmish]")
{
    const std::vector<std::pair<std::string, std::vector<unitTypeID>>> houses = {
        {"SkirmishRulesAtreides.brn", {unitTypeID::TRIKE, unitTypeID::QUAD}},
        {"SkirmishRulesHarkonnen.brn", {unitTypeID::QUAD, unitTypeID::TROOPER}},
        {"SkirmishRulesOrdos.brn", {unitTypeID::RAIDER, unitTypeID::QUAD}},
        {"SkirmishRulesSardaukar.brn", {unitTypeID::TRIKE, unitTypeID::QUAD}},
    };
    for (const auto &[file, scouts] : houses) {
        CAPTURE(file);
        ShippedSkirmishBrainRules rules(file);
        rules.blackboard.enemyDetected = true; // seeing a unit of the enemy is not enough
        rules.ticks(1);
        for (unitTypeID scout : scouts) {
            CHECK(std::ranges::contains(rules.commander.scoutedWith, std::optional<unitTypeID>{scout}));
        }

        rules.blackboard.enemyBaseFound = true;
        rules.commander.scoutedWith.clear();
        rules.ticks(30);
        CHECK(rules.commander.scoutedWith.empty());
    }
}

TEST_CASE("Shipped skirmish brain rules - the saboteur is sent to an enemy structure", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules("SkirmishRulesOrdos.brn");
    const brains::SquadId squad{8};
    rules.blackboard.idleUnits = {{unitTypeID::SABOTEUR, 1}};
    rules.ticks(1);
    REQUIRE(std::ranges::contains(rules.commander.assigned, std::pair{squad, unitTypeID::SABOTEUR}));

    rules.blackboard.idleUnits.clear();
    rules.blackboard.squadSizes[squad] = 1;
    rules.ticks(1);
    REQUIRE(std::ranges::contains(rules.commander.selected, squad));

    rules.blackboard.squadTargets = {squad};
    rules.ticks(1);
    REQUIRE(std::ranges::contains(rules.commander.moved_squads, squad));
}

TEST_CASE("Shipped skirmish brain rules - an incomplete wave attacks after its waiting time", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.enemyDetected = true;
    rules.blackboard.buildableUnits = {unitTypeID::SIEGETANK, unitTypeID::TANK};
    rules.blackboard.time = 100;
    rules.ticks(15); // a wave starts after a delay of at least 10 ticks
    const brains::SquadId wave{1};
    rules.blackboard.squadSizes[wave] = 1;
    rules.blackboard.squadUnits[{wave, unitTypeID::SIEGETANK}] = 1; // the tank stays missing
    rules.ticks(1);
    REQUIRE_FALSE(std::ranges::contains(rules.commander.selected, wave));

    rules.blackboard.time = 100000;
    rules.ticks(1);
    REQUIRE(std::ranges::contains(rules.commander.selected, wave));
}

TEST_CASE("Shipped skirmish brain rules - a wave that has fallen drops its target", "[ai][skirmish]")
{
    for (const char *file : {"SkirmishRulesAtreides.brn", "SkirmishRulesHarkonnen.brn", "SkirmishRulesOrdos.brn", "SkirmishRulesSardaukar.brn"}) {
        INFO(file);
        ShippedSkirmishBrainRules rules(file);
        const brains::SquadId wave{1};
        rules.blackboard.squadTargets = {wave};
        rules.ticks(1);
        REQUIRE(std::ranges::contains(rules.commander.released, wave));
    }
}

TEST_CASE("Shipped skirmish brain rules - a wave nobody joined in time starts over", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.enemyDetected = true;
    rules.blackboard.buildableUnits = {unitTypeID::SIEGETANK, unitTypeID::TANK};
    rules.blackboard.time = 100;
    rules.ticks(15); // a wave starts after a delay of at least 10 ticks
    REQUIRE(rules.memory.getVar("phase_1") == brains::ScriptValue{1});

    rules.blackboard.time = 100000;
    rules.ticks(1);
    REQUIRE(rules.memory.getVar("phase_1") == brains::ScriptValue{0});
}

TEST_CASE("Shipped skirmish brain rules - the end game goes for an enemy that was never seen", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.structures[structureID::CONSTYARD] = 0;
    rules.blackboard.squadSizes[brains::SquadId{7}] = 1;
    rules.ticks(2);
    REQUIRE(std::ranges::contains(rules.commander.targets, brains::SquadTarget::ANY_ENEMY));
}

TEST_CASE("Shipped skirmish brain rules - units are sent to an enemy seen near the base", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.memory.setVar("threat_cell", brains::ScriptValue{123});
    rules.memory.setVar("enemy_near_base", brains::ScriptValue{1});
    rules.ticks(1);
    REQUIRE(rules.commander.threats.size() == 1);
    REQUIRE(std::get<0>(rules.commander.threats[0]) == brains::CellId{123});
    REQUIRE(std::get<1>(rules.commander.threats[0]) >= 2);
    REQUIRE(rules.memory.getVar("enemy_near_base") == brains::ScriptValue{0});
}

TEST_CASE("Shipped skirmish brain rules - the death hand is fired when ready", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules("SkirmishRulesHarkonnen.brn");
    rules.blackboard.readySpecials = {brains::SpecialType::DEATHHAND};
    rules.commander.specialsWaiting = {brains::SpecialType::DEATHHAND};
    rules.ticks(1);
    REQUIRE(rules.commander.launched.size() == 1);
}

TEST_CASE("Shipped skirmish brain rules - without a construction yard the idle units attack", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules;
    rules.blackboard.structures.erase(structureID::CONSTYARD);
    rules.blackboard.idleUnits[unitTypeID::TANK] = 1;
    rules.ticks(1);
    REQUIRE(std::ranges::contains(rules.commander.assigned, std::pair<brains::SquadId, unitTypeID>{brains::SquadId{7}, unitTypeID::TANK}));
}

namespace {

std::vector<std::string> ruleNames(const brains::AIRuleRunner &runner)
{
    std::vector<std::string> names;
    for (const brains::RuleSnapshot &rule : runner.snapshot({}).rules) {
        names.push_back(rule.name);
    }
    return names;
}

// one SET rule that sets hit to 1 when it runs
std::string missionRule(const std::string &when)
{
    return "[StateVariables]\nhit = 0\n[Rule: r]\nWHEN " + when + "\nDO SET hit TO 1\nPRIORITY 1\nCOOLDOWN 1\n";
}

}

TEST_CASE("mission_level() - a rule that can never hold in the mission is left out, its start values stay", "[ai][mission]")
{
    const std::vector<std::string> never = {
        "mission_level() IS 5",
        "money() > 0 AND mission_level() IS 5",
        "NOT mission_level() IS 4",
        "mission_level() IS 5 OR mission_level() > 7",
        "NOT (money() > 0 OR mission_level() IS 4)",
        "mission_level() + 1 > 5"};
    for (const std::string &when : never) {
        INFO(when);
        const brains::AIRuleRunner runner(rulesFrom(missionRule(when)), 4);
        CHECK(ruleNames(runner).empty());
    }

    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(missionRule("mission_level() IS 5")), 4);
    tick(runner, blackboard, commander, 1, false, &memory);
    CHECK(memory.getVar("hit") == brains::ScriptValue{0});
}

TEST_CASE("mission_level() - a condition that always holds is not checked again", "[ai][mission]")
{
    const std::vector<std::string> always = {
        "mission_level() IS 4",
        "3 < mission_level() AND mission_level() < 6",
        "NOT mission_level() IS 5",
        "money() > 100 OR mission_level() IS 4",
        "NOT (money() > 100 AND mission_level() IS 5)"};
    for (const std::string &when : always) {
        INFO(when);
        FakeBlackboard blackboard;
        blackboard.mission = 9; // not asked anymore
        FakeCommander commander;
        brains::ScriptMemory memory;
        brains::AIRuleRunner runner(rulesFrom(missionRule(when)), 4);
        tick(runner, blackboard, commander, 1, false, &memory);
        CHECK(memory.getVar("hit") == brains::ScriptValue{1});
        CHECK(runner.snapshot(memory, &blackboard).reads.size() == 2); // money() and reserved_money() only
    }
}

TEST_CASE("mission_level() - what is left of a condition is still checked", "[ai][mission]")
{
    const std::vector<std::string> open = {
        "money() > 100 AND mission_level() IS 4",
        "money() > 100 OR mission_level() IS 5",
        "NOT (money() < 101 OR mission_level() IS 5)",
        "mission_level() IS 4 AND money() > mission_level() * 25"};
    for (const std::string &when : open) {
        INFO(when);
        brains::AIRuleRunner runner(rulesFrom(missionRule(when)), 4);
        FakeBlackboard blackboard;
        FakeCommander commander;
        for (const int credits : {50, 200}) {
            brains::ScriptMemory memory;
            blackboard.credits = credits;
            tick(runner, blackboard, commander, 1, false, &memory);
            CHECK(memory.getVar("hit") == brains::ScriptValue{credits > 100 ? 1 : 0});
        }
    }
}

TEST_CASE("mission_level() - the number is used in values and start values", "[ai][mission]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nstart = mission_level()\nnext = 0\n"
        "[Rule: r]\nWHEN next IS 0\nDO SET next TO mission_level() + 1\nPRIORITY 1\nCOOLDOWN 1\n"), 4);

    tick(runner, blackboard, commander, 1, false, &memory);

    CHECK(memory.getVar("start") == brains::ScriptValue{4});
    CHECK(memory.getVar("next") == brains::ScriptValue{5});
}

TEST_CASE("mission_level() - a rule about a worm loses the part that always holds", "[ai][mission]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.busy = {UnitId{1}};
    blackboard.readyToHunt = true;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: r]\nWHEN mission_level() > 2 AND ready_to_hunt()\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"), 4);

    REQUIRE(ruleNames(runner) == std::vector<std::string>{"r"});
    tick(runner, blackboard, commander, 1);

    // still asks ready_to_hunt(): the hunt ends after the rule was checked
    CHECK(commander.died == std::vector<UnitId>{UnitId{1}});
    CHECK(commander.huntsEnded == 1);
}

TEST_CASE("mission_level() - a rule about a worm that can never hold is left out", "[ai][mission]")
{
    const std::vector<std::string> never = {
        "mission_level() > 5 AND ready_to_hunt()",
        "ready_to_hunt() AND mission_level() > 5"};
    for (const std::string &when : never) {
        INFO(when);
        FakeBlackboard blackboard;
        blackboard.worms = {UnitId{1}};
        blackboard.readyToHunt = true;
        FakeCommander commander;
        brains::AIRuleRunner runner(rulesFrom("[Rule: r]\nWHEN " + when + "\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"), 4);

        CHECK(ruleNames(runner).empty());
        tick(runner, blackboard, commander, 1);
        CHECK(commander.died.empty());
        CHECK(commander.huntsEnded == 0); // before, the rule was still asked and ended the hunt
    }
}

TEST_CASE("mission_level() - an OR with a part that always holds no longer asks about the worm", "[ai][mission]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}};
    blackboard.busy = {UnitId{1}};
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: r]\nWHEN idle() OR mission_level() IS 4\nDO die()\nPRIORITY 1\nCOOLDOWN 1\n"), 4);

    tick(runner, blackboard, commander, 1);

    CHECK(commander.died == std::vector<UnitId>{UnitId{1}});
}

TEST_CASE("mission_level() - rules added by load_rules() are settled too", "[ai][mission][loadrules]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    commander.files["pack.brn"] = rulesFrom(
        "[StateVariables]\nhit = 0\n[Rule: Replaced]\nWHEN mission_level() IS 5\nDO SET hit TO 1\nPRIORITY 1\nCOOLDOWN 1\n"
        "[Rule: Never]\nWHEN mission_level() IS 5\nDO SET hit TO 1\nPRIORITY 1\nCOOLDOWN 1\n"
        "[Rule: Always]\nWHEN mission_level() IS 4\nDO SET hit TO 1\nPRIORITY 1\nCOOLDOWN 1\n");
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nhit = 0\n[Rule: Load]\nWHEN money() IS 0\nDO load_rules(\"pack.brn\")\nPRIORITY 9\nCOOLDOWN 100\n"
        "[Rule: Replaced]\nWHEN money() > 0\nDO SET hit TO 1\nPRIORITY 1\nCOOLDOWN 1\n"), 4);

    tick(runner, blackboard, commander, 100, false, &memory);

    CHECK(ruleNames(runner) == std::vector<std::string>{"Load", "Always"});
}

TEST_CASE("ONCE - a rule that is not about a worm is removed after it did its action", "[ai][once]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Once]\nWHEN 0 < 1\nDO train_unit(HARVESTER)\nPRIORITY 1\nCOOLDOWN 0\nONCE\n"
        "[Rule: Always]\nWHEN 0 < 1\nDO train_unit(TRIKE)\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 3);

    CHECK(std::ranges::count(commander.trained, unitTypeID::HARVESTER) == 1);
    CHECK(std::ranges::count(commander.trained, unitTypeID::TRIKE) == 3);
    CHECK(runner.snapshot(brains::ScriptMemory{}).rules.size() == 1);
}

TEST_CASE("ONCE - a rule whose action did nothing stays until it did it", "[ai][once]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    commander.canDo = false;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Once]\nWHEN 0 < 1\nDO train_unit(HARVESTER)\nPRIORITY 1\nCOOLDOWN 0\nONCE\n"));

    tick(runner, blackboard, commander, 3);
    REQUIRE(commander.trained.empty());
    REQUIRE(runner.snapshot(brains::ScriptMemory{}).rules.size() == 1);

    commander.canDo = true;
    tick(runner, blackboard, commander, 3);
    CHECK(commander.trained.size() == 1);
    CHECK(runner.snapshot(brains::ScriptMemory{}).rules.empty());
}

TEST_CASE("ONCE - the COOLDOWN of a rule starts after its action, so a ONCE rule does not wait for it", "[ai][once]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Once]\nWHEN 0 < 1\nDO train_unit(HARVESTER)\nPRIORITY 1\nCOOLDOWN 3\nONCE\n"));

    // a COOLDOWN starts after the action: the first one is not waited for
    tick(runner, blackboard, commander, 1);
    CHECK(commander.trained.size() == 1);
    CHECK(runner.snapshot(brains::ScriptMemory{}).rules.empty());
}

TEST_CASE("ONCE - a rule about worms acts for every worm that matches in that tick, then is gone", "[ai][once]")
{
    FakeBlackboard blackboard;
    blackboard.worms = {UnitId{1}, UnitId{2}};
    blackboard.cell = CellId{42};
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Once]\nWHEN idle()\nDO move_to_random_sandworm_cell()\nPRIORITY 1\nCOOLDOWN 1\nONCE\n"));

    tick(runner, blackboard, commander, 1);
    CHECK(commander.moved.size() == 2);

    // a worm that is idle later gets nothing
    blackboard.worms.push_back(UnitId{3});
    tick(runner, blackboard, commander, 5);
    CHECK(commander.moved.size() == 2);
    CHECK(runner.snapshot(brains::ScriptMemory{}).rules.empty());
}

TEST_CASE("ONCE - a rule about worms that matches no worm yet stays", "[ai][once]")
{
    FakeBlackboard blackboard;
    blackboard.cell = CellId{42};
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Once]\nWHEN idle()\nDO move_to_random_sandworm_cell()\nPRIORITY 1\nCOOLDOWN 1\nONCE\n"));

    tick(runner, blackboard, commander, 3);
    REQUIRE(runner.snapshot(brains::ScriptMemory{}).rules.size() == 1);

    blackboard.worms = {UnitId{1}};
    tick(runner, blackboard, commander, 3);
    CHECK(commander.moved.size() == 1);
    CHECK(runner.snapshot(brains::ScriptMemory{}).rules.empty());
}

TEST_CASE("ONCE - every copy of a FOR rule runs once on its own", "[ai][once]")
{
    FakeBlackboard blackboard;
    blackboard.yardIdle = true;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Build $s]\nFOR s IN WINDTRAP, REFINERY\nWHEN construction_yard_idle()\nDO build_structure($s)\n"
        "PRIORITY 1\nCOOLDOWN 0\nONCE\n"));

    // the construction channel takes one action per tick, the second copy waits for the next tick
    tick(runner, blackboard, commander, 1);
    CHECK(commander.built.size() == 1);
    CHECK(runner.snapshot(brains::ScriptMemory{}).rules.size() == 1);

    tick(runner, blackboard, commander, 5);
    CHECK(commander.built.size() == 2);
    CHECK(commander.built[0] != commander.built[1]);
    CHECK(runner.snapshot(brains::ScriptMemory{}).rules.empty());
}

TEST_CASE("ONCE - load_rules() with a file that holds the rule brings it back", "[ai][once][loadrules]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    commander.files["pack.brn"] = rulesFrom(
        "[Rule: Once]\nWHEN 0 < 1\nDO train_unit(HARVESTER)\nPRIORITY 1\nCOOLDOWN 0\nONCE\n");
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Once]\nWHEN 0 < 1\nDO train_unit(HARVESTER)\nPRIORITY 1\nCOOLDOWN 0\nONCE\n"
        "[Rule: Load]\nWHEN 0 < 1\nDO load_rules(\"pack.brn\")\nPRIORITY 5\nCOOLDOWN 5\nONCE\n"));

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.trained.size() == 1);

    // Load ran in tick 5 and put the rule back; it is removed again after it trained
    tick(runner, blackboard, commander, 10);
    CHECK(commander.trained.size() == 2);
    CHECK(runner.snapshot(brains::ScriptMemory{}).rules.empty());
}

TEST_CASE("rebuild_lost() builds the first lost structure of its list, one per tick", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.yardIdle = true;
    blackboard.lost = {{structureID::SILO, 1}, {structureID::REFINERY, 1}, {structureID::WINDTRAP, 1}};
    blackboard.affordableStructures = {structureID::SILO, structureID::REFINERY, structureID::WINDTRAP};
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Rebuild]\nWHEN construction_yard_idle()\nDO rebuild_lost(WINDTRAP, REFINERY, SILO)\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1);
    REQUIRE(commander.built == std::vector<structureID>{structureID::WINDTRAP});
    blackboard.lost.erase(structureID::WINDTRAP);
    tick(runner, blackboard, commander, 1);
    blackboard.lost.erase(structureID::REFINERY);
    tick(runner, blackboard, commander, 1);

    CHECK(commander.built == std::vector<structureID>{structureID::WINDTRAP, structureID::REFINERY, structureID::SILO});
}

TEST_CASE("rebuild_lost() starts a later structure while an earlier one is too expensive", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.yardIdle = true;
    blackboard.lost = {{structureID::REFINERY, 1}, {structureID::SILO, 1}};
    blackboard.affordableStructures = {structureID::SILO};
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Rebuild]\nWHEN construction_yard_idle()\nDO rebuild_lost(REFINERY, SILO)\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1);
    CHECK(commander.built == std::vector<structureID>{structureID::SILO});

    // the credits are there for the refinery: it goes first again
    blackboard.lost[structureID::SILO] = 1;
    blackboard.affordableStructures = {structureID::REFINERY, structureID::SILO};
    tick(runner, blackboard, commander, 1);
    CHECK(commander.built == std::vector<structureID>{structureID::SILO, structureID::REFINERY});
}

TEST_CASE("rebuild_lost() does nothing without a lost structure of its list, and does not take the construction channel", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.yardIdle = true;
    blackboard.lost = {{structureID::PALACE, 1}}; // not in the list
    blackboard.affordableStructures = {structureID::PALACE, structureID::SILO};
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Rebuild]\nWHEN construction_yard_idle()\nDO rebuild_lost(WINDTRAP, SILO)\nPRIORITY 2\nCOOLDOWN 0\n"
        "[Rule: Other]\nWHEN construction_yard_idle()\nDO build_structure(RADAR)\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 2);
    CHECK(commander.built == std::vector<structureID>{structureID::RADAR, structureID::RADAR});

    // a lost structure that nothing pays for does nothing either
    blackboard.lost = {{structureID::WINDTRAP, 1}};
    FakeCommander other;
    tick(runner, blackboard, other, 1);
    CHECK(other.built == std::vector<structureID>{structureID::RADAR});
}

TEST_CASE("rebuild_lost() skips a structure the commander can not start, and is due again when none starts", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.yardIdle = true;
    blackboard.lost = {{structureID::WINDTRAP, 1}, {structureID::REFINERY, 1}};
    blackboard.affordableStructures = {structureID::WINDTRAP, structureID::REFINERY};
    FakeCommander commander;
    commander.cannotBuild = {structureID::WINDTRAP};
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Rebuild]\nWHEN construction_yard_idle()\nDO rebuild_lost(WINDTRAP, REFINERY)\nPRIORITY 1\nCOOLDOWN 50\n"));

    tick(runner, blackboard, commander, 51);
    CHECK(commander.built == std::vector<structureID>{structureID::REFINERY});

    // nothing starts: the rule is due again next tick, it does not wait for its COOLDOWN again
    blackboard.lost = {{structureID::WINDTRAP, 1}};
    tick(runner, blackboard, commander, 51);
    CHECK(commander.built.size() == 1);
    commander.cannotBuild.clear();
    tick(runner, blackboard, commander, 1);
    CHECK(commander.built == std::vector<structureID>{structureID::REFINERY, structureID::WINDTRAP});
}

TEST_CASE("has_lost_structure() holds while any structure is lost", "[ai][build]")
{
    FakeBlackboard blackboard;
    blackboard.yardIdle = true;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Rebuild]\nWHEN has_lost_structure() AND construction_yard_idle()\nDO build_structure(SILO)\nPRIORITY 1\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 2);
    CHECK(commander.built.empty());

    blackboard.lost = {{structureID::WALL, 1}};
    tick(runner, blackboard, commander, 1);
    CHECK(commander.built.size() == 1);

    blackboard.lost = {{structureID::WALL, 0}};
    tick(runner, blackboard, commander, 2);
    CHECK(commander.built.size() == 1);
}

TEST_CASE("THROTTLE - a rule is not checked for its THROTTLE ticks after its conditions did not hold", "[ai][throttle]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nflag = 0\n"
        "[Rule: Train]\nWHEN flag IS 1\nDO train_unit(TANK)\nPRIORITY 1\nCOOLDOWN 0\nTHROTTLE 3\n"
        "[Rule: Raise]\nWHEN flag IS 0\nDO SET flag TO 1\nPRIORITY 0\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 1, false, &memory); // Train did not hold, the flag goes up
    REQUIRE(memory.getVar("flag") == brains::ScriptValue{1});

    tick(runner, blackboard, commander, 3, false, &memory); // Train is not checked
    CHECK(commander.trained.empty());
    tick(runner, blackboard, commander, 1, false, &memory);
    CHECK(commander.trained.size() == 1);
}

TEST_CASE("THROTTLE - a rule without THROTTLE is checked every tick", "[ai][throttle]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::ScriptMemory memory;
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\nflag = 0\n"
        "[Rule: Train]\nWHEN flag IS 1\nDO train_unit(TANK)\nPRIORITY 1\nCOOLDOWN 0\n"
        "[Rule: Raise]\nWHEN flag IS 0\nDO SET flag TO 1\nPRIORITY 0\nCOOLDOWN 0\n"));

    tick(runner, blackboard, commander, 2, false, &memory);
    CHECK(commander.trained.size() == 1);
}

TEST_CASE("THROTTLE - a rule whose action did nothing is not checked for its THROTTLE ticks", "[ai][throttle]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    commander.canDo = false;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Train]\nWHEN 0 < 1\nDO train_unit(TANK)\nPRIORITY 1\nCOOLDOWN 20\nTHROTTLE 4\n"));

    tick(runner, blackboard, commander, 1);
    commander.canDo = true;
    tick(runner, blackboard, commander, 4); // throttled, and not by the COOLDOWN of 20
    CHECK(commander.trained.empty());
    tick(runner, blackboard, commander, 1);
    CHECK(commander.trained.size() == 1);

    tick(runner, blackboard, commander, 20); // now the COOLDOWN
    CHECK(commander.trained.size() == 1);
    tick(runner, blackboard, commander, 1);
    CHECK(commander.trained.size() == 2);
}

TEST_CASE("COOLDOWN - the rule is not checked for that many ticks after its action, the first action is not waited for", "[ai][throttle]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Train]\nWHEN 0 < 1\nDO train_unit(TANK)\nPRIORITY 1\nCOOLDOWN 3\nTHROTTLE 1\n"));

    tick(runner, blackboard, commander, 1);
    CHECK(commander.trained.size() == 1);
    tick(runner, blackboard, commander, 3);
    CHECK(commander.trained.size() == 1);
    CHECK(runner.snapshot(brains::ScriptMemory{}).rules[0].left == 0);
    tick(runner, blackboard, commander, 1);
    CHECK(commander.trained.size() == 2);
}

TEST_CASE("THROTTLE - a rule starts with a random number of inactive ticks below its THROTTLE", "[ai][throttle]")
{
    const std::string text = "[Rule: A]\nWHEN 0 < 1\nDO train_unit(TANK)\nPRIORITY 1\nCOOLDOWN 5\nTHROTTLE 3\n";
    FakeCommander commander;

    FakeBlackboard lowest; // a random number of 0: checked in the first tick
    brains::AIRuleRunner first(rulesFrom(text));
    tick(first, lowest, commander, 1);
    CHECK(commander.trained.size() == 1);

    FakeBlackboard highest; // a random number of 2, the most below 3: the first two ticks are inactive
    highest.randomResult = 2;
    brains::AIRuleRunner third(rulesFrom(text));
    tick(third, highest, commander, 2);
    CHECK(commander.trained.size() == 1);
    tick(third, highest, commander, 1);
    CHECK(commander.trained.size() == 2);

    FakeBlackboard beyond; // a number that is not below the THROTTLE is brought below it: 7 % 3 = 1
    beyond.randomResult = 7;
    brains::AIRuleRunner second(rulesFrom(text));
    tick(second, beyond, commander, 1);
    CHECK(commander.trained.size() == 2);
    tick(second, beyond, commander, 1);
    CHECK(commander.trained.size() == 3);
}

TEST_CASE("THROTTLE - a rule without THROTTLE draws no random start", "[ai][throttle]")
{
    FakeBlackboard blackboard;
    blackboard.randomResult = 9;
    FakeCommander commander;
    brains::AIRuleRunner runner(rulesFrom("[Rule: A]\nWHEN 0 < 1\nDO train_unit(TANK)\nPRIORITY 1\nCOOLDOWN 5\n"));
    tick(runner, blackboard, commander, 1);
    CHECK(commander.trained.size() == 1);
    CHECK(blackboard.randomBelow == 0);
}

TEST_CASE("Shipped rules - every rule that is not about a worm has a THROTTLE of 5, or of 2 when it answers an attack or a loss", "[ai][throttle]")
{
    for (const char *file : {"AwakeCommon.brn", "CampaignRulesCommon.brn", "CampaignRulesAtreides.brn", "CampaignRulesHarkonnen.brn",
                             "CampaignRulesOrdos.brn", "CampaignRulesSardaukar.brn", "SkirmishRulesAtreides.brn", "SkirmishRulesHarkonnen.brn",
                             "SkirmishRulesOrdos.brn", "SkirmishRulesSardaukar.brn", "SkirmishRules.brn",
                             "SteeringRules.brn"}) {
        for (const brains::AIRule &rule : loadedShippedRules(file).rules) {
            INFO(file << ": " << rule.name);
            const int throttle = std::to_underlying(rule.throttle);
            CHECK((throttle == 5 || throttle == 2));
        }
    }

    const brains::AIRuleSet awake = loadedShippedRules("AwakeCommon.brn");
    REQUIRE(awake.rules.size() == 1);
    CHECK(std::to_underlying(awake.rules[0].throttle) == 2); // rebuilds what was lost

    for (const brains::AIRule &rule : loadedShippedRules("SandwormRules.brn").rules) {
        CHECK(std::to_underlying(rule.throttle) == 0); // the rules of a worm have no THROTTLE
    }
}

namespace {

using brains::BuildQueue;

// two rules for the same factory, a third for another one
brains::AIRuleSet queueRules()
{
    return rulesFrom(
        "[Rule: Tank]\nWHEN 0 < 1\nDO train_unit(TANK)\nPRIORITY 5\nCOOLDOWN 4\nTHROTTLE 3\n"
        "[Rule: Launcher]\nWHEN 0 < 1\nDO train_unit(LAUNCHER)\nPRIORITY 4\nCOOLDOWN 4\nTHROTTLE 2\n"
        "[Rule: Quad]\nWHEN 0 < 1\nDO train_unit(QUAD)\nPRIORITY 1\nCOOLDOWN 4\nTHROTTLE 5\n");
}

void setUpFactories(FakeBlackboard &blackboard)
{
    blackboard.unitQueues = {{unitTypeID::TANK, BuildQueue::HEAVY_FACTORY},
                             {unitTypeID::LAUNCHER, BuildQueue::HEAVY_FACTORY},
                             {unitTypeID::QUAD, BuildQueue::LIGHT_FACTORY}};
}

}

TEST_CASE("Build queues - a rule that starts something ends the walk through its queue for this tick", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    setUpFactories(blackboard);
    brains::AIRuleRunner runner(queueRules());

    tick(runner, blackboard, commander, 1, false);

    // the tank and the quad, each from its own factory; the launcher would find the heavy factory busy
    CHECK(std::ranges::count(commander.trained, unitTypeID::TANK) == 1);
    CHECK(std::ranges::count(commander.trained, unitTypeID::QUAD) == 1);
    CHECK(std::ranges::count(commander.trained, unitTypeID::LAUNCHER) == 0);
}

TEST_CASE("Build queues - the queues go in a fixed order, whatever the PRIORITY of their rules", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    blackboard.unitQueues = {{unitTypeID::TANK, BuildQueue::HEAVY_FACTORY}, {unitTypeID::QUAD, BuildQueue::LIGHT_FACTORY}};
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\ngo = 0\n"
        "[Rule: Quad]\nWHEN 0 < 1\nDO train_unit(QUAD)\nPRIORITY 100\nCOOLDOWN 4\n"
        "[Rule: Tank]\nWHEN 0 < 1\nDO train_unit(TANK)\nPRIORITY 1\nCOOLDOWN 4\n"
        "[Rule: Yard]\nWHEN go IS 1\nDO build_structure(WINDTRAP)\nPRIORITY 1\nCOOLDOWN 4\n"
        "[Rule: Start]\nWHEN 0 < 1\nDO SET go TO 1\nPRIORITY 1\nCOOLDOWN 4\n"));

    tick(runner, blackboard, commander, 1, false);

    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::TANK, unitTypeID::QUAD});
    // the general rule (SET) goes first, so the yard rule that reads it can act in the same tick
    CHECK(commander.built == std::vector<structureID>{structureID::WINDTRAP});
}

TEST_CASE("Build queues - a rule that fails for its own reason lets the next rule of the queue try", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    setUpFactories(blackboard);
    commander.cannotTrain = {unitTypeID::TANK}; // the player can not pay for it
    brains::AIRuleRunner runner(queueRules());

    tick(runner, blackboard, commander, 1, false);

    CHECK(std::ranges::count(commander.trained, unitTypeID::LAUNCHER) == 1);
}

TEST_CASE("Build queues - a busy building stops its rules without a check, the others go on", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    setUpFactories(blackboard);
    blackboard.busyQueues = {BuildQueue::HEAVY_FACTORY};
    brains::AIRuleRunner runner(queueRules());

    tick(runner, blackboard, commander, 1, false);

    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::QUAD});
    for (const auto &rule : runner.snapshot(brains::ScriptMemory{}).rules) {
        // the first rule of the queue found it busy, the rest was not even asked
        CHECK((rule.name == "Tank") == (rule.blocked == brains::RuleBlock::QUEUE));
    }
}

TEST_CASE("Build queues - a queue that is not idle is skipped and not asked again every tick", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    setUpFactories(blackboard);
    // not idle covers busy and missing; the fake cannot tell them apart (PlayerAIBlackboard needs a whole player to test)
    blackboard.busyQueues = {BuildQueue::HEAVY_FACTORY};
    brains::AIRuleRunner runner(queueRules());

    tick(runner, blackboard, commander, 1, false);
    const auto blockedTank = [&] {
        for (const auto &rule : runner.snapshot(brains::ScriptMemory{}).rules) {
            if (rule.name == "Tank") return rule.blocked == brains::RuleBlock::QUEUE;
        }
        return false;
    };
    CHECK(blockedTank());

    // the throttle is kept: the next tick the rule is resting, so it is not asked again
    tick(runner, blackboard, commander, 1, false);
    CHECK_FALSE(blockedTank());
}

TEST_CASE("Build queues - the rules of a busy queue wait together for the lowest THROTTLE of the queue", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    setUpFactories(blackboard);
    blackboard.busyQueues = {BuildQueue::HEAVY_FACTORY};
    brains::AIRuleRunner runner(queueRules());
    brains::ScriptMemory memory;

    // busy: the tank (THROTTLE 3) and the launcher (THROTTLE 2) wait together for the lowest throttle
    tick(runner, blackboard, commander, 6, false, &memory);
    CHECK(std::ranges::count(commander.trained, unitTypeID::TANK) == 0);
    CHECK(std::ranges::count(commander.trained, unitTypeID::LAUNCHER) == 0);

    // the building is idle again: the queue wakes and the first rule that can act does, on time
    blackboard.busyQueues.clear();
    tick(runner, blackboard, commander, 1, false, &memory);
    CHECK(std::ranges::count(commander.trained, unitTypeID::TANK) == 1);
}

TEST_CASE("Build queues - place_structure does not wait for a free construction yard", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    blackboard.busyQueues = {BuildQueue::CONSTRUCTION_YARD};
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Build]\nWHEN 0 < 1\nDO build_structure(WINDTRAP)\nPRIORITY 9\nCOOLDOWN 4\n"
        "[Rule: Place]\nWHEN 0 < 1\nDO place_structure()\nPRIORITY 1\nCOOLDOWN 4\n"));

    tick(runner, blackboard, commander, 1, false);

    CHECK(commander.built.empty());
    CHECK(commander.placed == 1);
}

TEST_CASE("Build queues - a unit without a factory in its queue does not stop the other rules", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    brains::AIRuleRunner runner(queueRules()); // the units have no queue: GENERAL

    tick(runner, blackboard, commander, 1, false);

    CHECK(commander.trained.size() == 3);
}

TEST_CASE("CreditReservation - what started in this tick is spent until the next tick", "[ai][reserve]")
{
    brains::CreditReservation reservation;

    CHECK(reservation.allows(1000, 600));
    reservation.commit(600);
    CHECK(reservation.committed() == 600);
    CHECK_FALSE(reservation.allows(1000, 600));
    CHECK(reservation.allows(1000, 400));

    // the item that has the reservation cannot spend credits that are gone
    reservation.reserve(brains::BuildItem{structureID::PALACE}, 999);
    CHECK_FALSE(reservation.allows(1000, 999, brains::BuildItem{structureID::PALACE}));

    reservation.newTick();
    CHECK(reservation.committed() == 0);
    CHECK(reservation.allows(1000, 999, brains::BuildItem{structureID::PALACE}));
}
TEST_CASE("Build queues - a queue in which no rule started something sleeps until an event wakes it", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    setUpFactories(blackboard);
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\ngo = 0\n"
        "[Rule: Tank]\nWHEN go IS 1\nDO train_unit(TANK)\nPRIORITY 5\nCOOLDOWN 4\nTHROTTLE 5\n"
        "[Rule: Launcher]\nWHEN go IS 1\nDO train_unit(LAUNCHER)\nPRIORITY 4\nCOOLDOWN 4\nTHROTTLE 5\n"));
    brains::ScriptMemory memory;

    tick(runner, blackboard, commander, 1, false, &memory); // nothing holds: the queue sleeps
    memory.setVar("go", brains::ScriptValue{1});
    tick(runner, blackboard, commander, 2, false, &memory);
    CHECK(commander.trained.empty());

    runner.wakeQueues();
    tick(runner, blackboard, commander, 1, false, &memory);
    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::TANK});
}

TEST_CASE("Build queues - without an event a sleeping queue is checked again after its THROTTLE", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    setUpFactories(blackboard);
    brains::AIRuleRunner runner(rulesFrom(
        "[StateVariables]\ngo = 0\n"
        "[Rule: Tank]\nWHEN go IS 1\nDO train_unit(TANK)\nPRIORITY 5\nCOOLDOWN 4\nTHROTTLE 5\n"));
    brains::ScriptMemory memory;

    tick(runner, blackboard, commander, 1, false, &memory);
    memory.setVar("go", brains::ScriptValue{1});
    tick(runner, blackboard, commander, 4, false, &memory);
    CHECK(commander.trained.empty());
    tick(runner, blackboard, commander, 2, false, &memory);
    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::TANK});
}

TEST_CASE("Build queues - a wake does not cut a COOLDOWN short", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    setUpFactories(blackboard);
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Tank]\nWHEN 0 < 1\nDO train_unit(TANK)\nPRIORITY 5\nCOOLDOWN 10\nTHROTTLE 2\n"));

    tick(runner, blackboard, commander, 1, false);
    CHECK(commander.trained.size() == 1);
    runner.wakeQueues();
    tick(runner, blackboard, commander, 5, false);
    CHECK(commander.trained.size() == 1);
}

TEST_CASE("Build queues - a building that becomes idle wakes its queue", "[ai][queue]")
{
    FakeBlackboard blackboard;
    FakeCommander commander;
    setUpFactories(blackboard);
    blackboard.busyQueues = {BuildQueue::HEAVY_FACTORY};
    brains::AIRuleRunner runner(rulesFrom(
        "[Rule: Tank]\nWHEN 0 < 1\nDO train_unit(TANK)\nPRIORITY 5\nCOOLDOWN 4\nTHROTTLE 5\n"));

    tick(runner, blackboard, commander, 2, false); // busy: the rule waits its THROTTLE
    blackboard.busyQueues.clear();
    tick(runner, blackboard, commander, 1, false);
    CHECK(commander.trained == std::vector<unitTypeID>{unitTypeID::TANK});
}

TEST_CASE("Shipped skirmish brain rules - Harkonnen keeps troopers and launchers home against aircraft", "[ai][skirmish]")
{
    ShippedSkirmishBrainRules rules("SkirmishRulesHarkonnen.brn");
    rules.blackboard.buildableUnits = {unitTypeID::HARKONNEN_TROOPERS, unitTypeID::LAUNCHER};
    rules.blackboard.idleFactories = {structureID::WOR, structureID::HEAVYFACTORY};

    rules.ticks(10);
    REQUIRE(std::ranges::contains(rules.commander.trained, unitTypeID::HARKONNEN_TROOPERS));
    REQUIRE(std::ranges::contains(rules.commander.trained, unitTypeID::LAUNCHER));
}
