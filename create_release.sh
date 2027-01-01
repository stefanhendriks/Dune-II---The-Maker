#!/bin/bash
set -euo pipefail

echo
echo "Prepare binary package (./bin) of D2TM."
echo
echo
echo "1. Removing bin directory"
rm -rf bin
echo "2. Creating new bin directory"
mkdir bin
echo "3. Creating campaign directory"
mkdir bin/campaign
mkdir bin/campaign/atreides
mkdir bin/campaign/ordos
mkdir bin/campaign/harkonnen
mkdir bin/campaign/sardaukar
mkdir bin/campaign/maps
mkdir bin/campaign/briefings
echo "4. Copying campaign files"
cp resources/bin/campaign/atreides/*.* bin/campaign/atreides
cp resources/bin/campaign/ordos/*.* bin/campaign/ordos
cp resources/bin/campaign/harkonnen/*.* bin/campaign/harkonnen
cp resources/bin/campaign/sardaukar/*.* bin/campaign/sardaukar
cp resources/bin/campaign/maps/*.* bin/campaign/maps
cp resources/bin/campaign/briefings/*.* bin/campaign/briefings
cp resources/bin/campaign/info.txt bin/campaign/info.txt
cp resources/tools/zoomap/zoo.ini bin/campaign/maps/zoo.ini
echo "5. Creating new data directory"
mkdir bin/data
mkdir bin/data/scenes
mkdir bin/data/bmp
echo "6. Copying data files"
cp resources/bin/data/*.dat bin/data
cp resources/bin/data/*.fon bin/data
cp resources/bin/data/*.ttf bin/data
echo "7. Copying scenes"
cp resources/bin/data/scenes/*.* bin/data/scenes
echo "8. Create save game directories"
mkdir bin/save
mkdir bin/save/atreides
mkdir bin/save/harkonnen
mkdir bin/save/ordos
mkdir bin/save/skirmish
echo "9. Create skirmish directory"
mkdir bin/skirmish
cp resources/bin/skirmish/*.ini bin/skirmish
echo "10. Copying dll files"
echo "TODO TODO TODO"
echo "11. Copy executable"
cp -p build/d2tm bin
echo "12. Copy houses file (houses.ini)"
cp resources/houses.ini.org bin/houses.ini
cp resources/structures.ini.org bin/structures.ini
cp resources/units.ini.org bin/units.ini
cp resources/bullets.ini.org bin/bullets.ini
cp resources/terrain.ini.org bin/terrain.ini
cp resources/specials.ini.org bin/specials.ini
cp resources/upgrades.ini.org bin/upgrades.ini
cp resources/particles.ini.org bin/particles.ini
mkdir -p bin/techtree
cp resources/techtree/*.ini bin/techtree
cp resources/bin/settings.ini bin
cp resources/bin/AI.ini bin
cp resources/bin/SandwormRules.brn bin
cp resources/bin/EmptyRules.brn bin
cp resources/bin/CampaignRules*.brn bin
cp resources/bin/AwakeCommon.brn bin
cp resources/bin/SkirmishRules*.brn bin
echo "13. Copy txt files"
cp resources/doc/versionhistory.txt bin
cp resources/doc/controls.txt bin
echo "Done."