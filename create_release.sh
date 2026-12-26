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
mkdir bin/ini
cp resources/bin/ini/houses.ini.org bin/ini/houses.ini
cp resources/bin/ini/structures.ini.org bin/ini/structures.ini
cp resources/bin/ini/units.ini.org bin/ini/units.ini
cp resources/bin/ini/bullets.ini.org bin/ini/bullets.ini
cp resources/bin/ini/terrain.ini.org bin/ini/terrain.ini
cp resources/bin/ini/specials.ini.org bin/ini/specials.ini
cp resources/bin/ini/upgrades.ini.org bin/ini/upgrades.ini
cp resources/bin/ini/particles.ini.org bin/ini/particles.ini
mkdir -p bin/ini/techtree
cp resources/bin/ini/techtree/*.ini bin/ini/techtree
cp resources/bin/ini/settings.ini bin/ini
cp resources/bin/ini/AI.ini bin/ini
mkdir bin/brn
cp resources/bin/brn/SandwormRules.brn bin/brn
cp resources/bin/brn/EmptyRules.brn bin/brn
cp resources/bin/brn/CampaignRules*.brn bin/brn
cp resources/bin/brn/AwakeCommon.brn bin/brn
cp resources/bin/brn/SkirmishRules*.brn bin/brn
echo "13. Copy txt files"
cp resources/doc/versionhistory.txt bin
cp resources/doc/controls.txt bin
echo "Done."