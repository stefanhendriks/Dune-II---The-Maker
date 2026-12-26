@echo off
cls 
echo.
echo Prepare binary package (./bin) of D2TM. 
echo.
echo.
echo 1. Removing bin directory
if exist bin rd /S /Q bin || exit /b 1
echo 2. Creating new bin directory
mkdir bin || exit /b 1
echo 3. Creating campaign directory
mkdir bin\campaign || exit /b 1
mkdir bin\campaign\atreides || exit /b 1
mkdir bin\campaign\ordos || exit /b 1
mkdir bin\campaign\harkonnen || exit /b 1
mkdir bin\campaign\sardaukar || exit /b 1
mkdir bin\campaign\maps || exit /b 1
mkdir bin\campaign\briefings || exit /b 1
echo 4. Copying campaign files
copy resources\bin\campaign\atreides\*.* bin\campaign\atreides || exit /b 1
copy resources\bin\campaign\ordos\*.* bin\campaign\ordos || exit /b 1
copy resources\bin\campaign\harkonnen\*.* bin\campaign\harkonnen || exit /b 1
copy resources\bin\campaign\sardaukar\*.* bin\campaign\sardaukar || exit /b 1
copy resources\bin\campaign\maps\*.* bin\campaign\maps || exit /b 1
copy resources\bin\campaign\briefings\*.* bin\campaign\briefings || exit /b 1
copy resources\bin\campaign\info.txt bin\campaign\info.txt || exit /b 1
copy resources\tools\zoomap\zoo.ini bin\campaign\maps\zoo.ini || exit /b 1
echo 5. Creating new data directory
mkdir bin\data || exit /b 1
mkdir bin\data\scenes || exit /b 1
mkdir bin\data\bmp || exit /b 1
echo 6. Copying data files
copy resources\bin\data\*.dat bin\data || exit /b 1
copy resources\bin\data\*.fon bin\data || exit /b 1
copy resources\bin\data\*.ttf bin\data || exit /b 1
echo 7. Copying scenes
copy resources\bin\data\scenes\*.* bin\data\scenes || exit /b 1
echo 8. Create save game directories
mkdir bin\save || exit /b 1
mkdir bin\save\atreides || exit /b 1
mkdir bin\save\harkonnen || exit /b 1
mkdir bin\save\ordos || exit /b 1
mkdir bin\save\skirmish || exit /b 1
echo 9. Create skirmish directory
mkdir bin\skirmish || exit /b 1
copy resources\bin\skirmish\*.ini bin\skirmish || exit /b 1
echo 10. Copying dll files
copy resources\dll\*.* bin || exit /b 1
echo 11. Copy executable from build dir
copy build\*.exe bin || exit /b 1
echo 12. Copy houses file (houses.ini)
mkdir bin\ini || exit /b 1
copy resources\bin\ini\houses.ini.org bin\ini\houses.ini || exit /b 1
copy resources\bin\ini\structures.ini.org bin\ini\structures.ini || exit /b 1
copy resources\bin\ini\units.ini.org bin\ini\units.ini || exit /b 1
copy resources\bin\ini\bullets.ini.org bin\ini\bullets.ini || exit /b 1
copy resources\bin\ini\terrain.ini.org bin\ini\terrain.ini || exit /b 1
copy resources\bin\ini\specials.ini.org bin\ini\specials.ini || exit /b 1
copy resources\bin\ini\upgrades.ini.org bin\ini\upgrades.ini || exit /b 1
copy resources\bin\ini\particles.ini.org bin\ini\particles.ini || exit /b 1
mkdir bin\ini\techtree || exit /b 1
copy resources\bin\ini\techtree\*.ini bin\ini\techtree || exit /b 1
copy resources\bin\ini\settings.ini bin\ini || exit /b 1
copy resources\bin\ini\AI.ini bin\ini || exit /b 1
mkdir bin\brn || exit /b 1
copy resources\bin\brn\SandwormRules.brn bin\brn || exit /b 1
copy resources\bin\brn\EmptyRules.brn bin\brn || exit /b 1
copy resources\bin\brn\CampaignRules*.brn bin\brn || exit /b 1
copy resources\bin\brn\AwakeCommon.brn bin\brn || exit /b 1
copy resources\bin\brn\SkirmishRules*.brn bin\brn || exit /b 1
echo 13. Copy txt files
copy resources\doc\versionhistory.txt bin || exit /b 1
copy resources\doc\controls.txt bin || exit /b 1
copy resources\bin\windowed.bat bin || exit /b 1
echo Done.
