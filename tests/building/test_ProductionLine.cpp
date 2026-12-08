#include <catch2/catch_test_macros.hpp>

#include "building/ProductionLine.hpp"

#include <array>

namespace {

struct FakeItem {
    int list;
    int subList;
    bool building;

    int getList() const { return list; }
    int getSubList() const { return subList; }
    bool isBuilding() const { return building; }
};

constexpr int UNITS = 1;
constexpr int FOOT_UNITS = 2;

}

TEST_CASE("a free factory does not wait for another factory in the same sidebar tab", "[building]")
{
    // light factory, heavy factory and high tech share the units tab; barracks and WOR share the infantry tab
    FakeItem quad{UNITS, 1, true};
    FakeItem tank{UNITS, 2, false};
    FakeItem carryAll{UNITS, 3, false};
    FakeItem soldier{FOOT_UNITS, 4, true};
    FakeItem trooper{FOOT_UNITS, 5, false};
    const std::array<FakeItem *, 6> items{&quad, &tank, &carryAll, &soldier, &trooper, nullptr};

    CHECK_FALSE(isProductionLineBusy(items, &tank));
    CHECK_FALSE(isProductionLineBusy(items, &carryAll));
    CHECK_FALSE(isProductionLineBusy(items, &trooper));
}

TEST_CASE("a unit waits for the unit its own factory is building", "[building]")
{
    FakeItem harvester{UNITS, 2, true};
    FakeItem tank{UNITS, 2, false};
    const std::array<FakeItem *, 2> items{&harvester, &tank};

    CHECK(isProductionLineBusy(items, &tank));
    CHECK_FALSE(isProductionLineBusy(items, &harvester));
}
