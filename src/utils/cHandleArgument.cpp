/**
 * @file cHandleArgument.cpp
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

#include "cHandleArgument.h"
#include <iostream>
#include <string>
#include <format>

const std::map<std::string, cHandleArgument::Options> cHandleArgument::optionStrings{
    {"-game",                   Options::GAME},
    {"-windowed",               Options::WINDOWED},
    {"-fullscreen",             Options::FULLSCREEN},
    {"-integerscale",           Options::INTEGERSCALE},
    {"-letterbox",              Options::LETTERBOX},
    {"-nomusic",                Options::NOMUSIC},
    {"-nosound",                Options::NOSOUND},
    {"-debug",                  Options::DEBUG},
    {"-debug-units",            Options::DEBUG_UNITS},
    {"-noai",                   Options::NOAI},
    {"-oneai",                  Options::ONEAI},
    {"-nowormai",               Options::NOWORMAI},
    {"-noreinforcements",       Options::NOREINFORCEMENTS},
    {"-noairest",               Options::NOAIREST},
    {"-skirmishrules",          Options::SKIRMISHRULES},
    {"--auto-test",             Options::AUTOTEST},
    {"--in_game_duration",      Options::IN_GAME_DURATION},
    {"--number_party",          Options::NUMBER_PARTY},
    {"-nodraw",                 Options::NODRAW},
    {"-screenWidth",            Options::SCREENX},
    {"-screenHeight",           Options::SCREENY},
    {"-usages",                 Options::USAGES},
    {"-autopause",              Options::PAUSE_WHEN_LOSING_FOCUS},
    {"-fogofwar",               Options::FOG_OF_WAR},
    {"-prefs",                  Options::PREFERENCES},
    {"-network",                Options::NETWORK},
    {"--help",                  Options::HELP},
    {"-help",                   Options::HELP},
    {"-h",                      Options::HELP}
};

int cHandleArgument::handleArguments(int argc, char *argv[], InitialGameSettings *settings)
{
    if (argc < 2) {
        return 0;
    }

    for (int i = 1; i < argc; i++) {
        std::string command = argv[i];
        auto itr = optionStrings.find(command);
        if (itr == optionStrings.end()) {
            std::cerr << "Unknown option " << command << ", use --help for instructions\n";
            throw std::runtime_error(std::format("invokes game with unknown option {}",command));
        }

        switch (itr->second) {
            case Options::HELP:
                printInstructions();
                return HELP_REQUESTED;
            case Options::GAME:
                if ((i + 1) < argc) {
                    i++;
                    settings->rulesDirectory = std::string(argv[i]);
                } else {
                    throw std::runtime_error("invokes game but no value assigned");
                }
                break;
            case Options::WINDOWED:
                settings->windowed = true;
                break;
            case Options::FULLSCREEN:
                settings->windowed = false;
                break;
            case Options::INTEGERSCALE:
                settings->scalingMode = eScalingMode::INTEGER_SCALE;
                break;
            case Options::LETTERBOX:
                settings->scalingMode = eScalingMode::LETTERBOX;
                break;
            case Options::NOMUSIC:
                settings->playMusic = false;
                break;
            case Options::NOSOUND:
                settings->playSound = false;
                settings->playMusic = false;
                break;
            case Options::DEBUG:
                settings->debugMode = true;
                break;
            case Options::DEBUG_UNITS:
                settings->drawUnitDebug = true;
                break;
            case Options::NOAI:
                settings->disableAI = true;
                break;
            case Options::ONEAI:
                settings->oneAi = true;
                break;
            case Options::NOWORMAI:
                settings->disableWormAi = true;
                break;
            case Options::NOREINFORCEMENTS:
                settings->disableReinforcements = true;
                break;
            case Options::NOAIREST:
                settings->noAiRest = true;
                break;
            case Options::SKIRMISHRULES:
                settings->skirmishRules = true;
                break;
            case Options::AUTOTEST:
                settings->autoTest = true;
                break;
            case Options::NODRAW:
                settings->autoTestNoDraw = true;
                break;
            case Options::IN_GAME_DURATION:
            case Options::NUMBER_PARTY: {
                const int value = (i + 1) < argc ? std::atoi(argv[++i]) : 0;
                if (value < 1) {
                    throw std::runtime_error(command + " needs a number of at least 1");
                }
                (itr->second == Options::IN_GAME_DURATION ? settings->autoTestMinutes : settings->autoTestGames) = value;
                break;
            }
            case Options::SCREENX:
                if ((i + 1) < argc) {
                    i++;
                    settings->screenW = std::stoi(argv[i]);
                } else {
                    throw std::runtime_error("invokes screenX but no value assigned");
                }
                break;
            case Options::SCREENY:
                if ((i + 1) < argc) {
                    i++;
                    settings->screenH = std::stoi(argv[i]);
                } else {
                    throw std::runtime_error("invokes screenY but no value assigned");
                }
                break;
            case Options::USAGES:
                settings->drawUsages = true;
                break;
            case Options::PAUSE_WHEN_LOSING_FOCUS:
                settings->pauseWhenLosingFocus = true;
                break;
            case Options::FOG_OF_WAR:
                settings->fogOfWarEnabled = true;
                break;
            case Options::NETWORK:
                settings->useNetwork = true;
                break;
            case Options::PREFERENCES:
                // main loads the preferences before it handles the other arguments, so those win
                break;
        }
    }
    return 0;
}

void cHandleArgument::printInstructions() const
{
    std::cout << "\n";
    std::cout << "Usage: d2tm[.exe] [-windowed] [-screenWidth <width>] ...\n\n";
    std::cout << "Graphics\n";
    std::cout << "--------\n\n";
    std::cout << "-windowed              - Run game in window instead of fullscreen\n";
    std::cout << "-fullscreen            - Run game in fullscreen instead of windowed\n";
    std::cout << "-screenWidth <value>   - Width of screen / window (minimum 800)\n";
    std::cout << "-screenHeight <value>  - Height of screen / window (minimum 600)\n";
    std::cout << "-integerscale          - Fullscreen scales in whole steps (1x, 2x, ...), may leave black bars\n";
    std::cout << "-letterbox             - Fullscreen fills the screen edge to edge at a fractional scale\n";
    std::cout << "\n\n";
    std::cout << "Sound/Music\n";
    std::cout << "-----------\n\n";
    std::cout << "-nosound               - Run game without any sounds or music\n";
    std::cout << "-nomusic               - Use sound effects only, no music\n";
    std::cout << "\n\n";
    std::cout << "Experimental\n";
    std::cout << "------------\n\n";
    std::cout << "-game <directory>      - Directory to read the rules INI files from (houses.ini, units.ini, ...), default is the current directory\n";
    std::cout << "\n\n";
    std::cout << "Other\n";
    std::cout << "---------\n\n";
    std::cout << "-autopause             - Pauses game when losing focus\n";
    std::cout << "-fogofwar              - Enable fog of war\n";
    std::cout << "-network               - Listen for commands on TCP port 5700 (HELLO), for tools running next to the game\n";
    std::cout << "-prefs                 - Start with the options saved when the game was last closed (other arguments win)\n";
    std::cout << "\n\n";
    std::cout << "Debugging\n";
    std::cout << "---------\n\n";
    std::cout << "-debug                 - Run in debug mode\n";
    std::cout << "-debug-units           - Draw additional debug info about units\n";
    std::cout << "--auto-test            - With -debug: the skirmish you start is replayed without you, as fast as possible, adding to perf_*.csv, then exit\n";
    std::cout << "--in_game_duration <m> - With --auto-test: game minutes per game (default 15)\n";
    std::cout << "--number_party <n>     - With --auto-test: number of games (default 5)\n";
    std::cout << "-nodraw                - With --auto-test: draw nothing once a skirmish is started\n";
    std::cout << "-noai                  - Disable player AI's\n";
    std::cout << "-nowormai              - Disable worm AI\n";
    std::cout << "-oneai                 - Disable all but one player AI\n";
    std::cout << "-noreinforcements      - Disable reinforcements (Campaign mode)\n";
    std::cout << "-noairest              - Disable initial delay of skirmish AI before becoming active\n";
    std::cout << "-skirmishrules         - Skirmish computer players run SkirmishBrainRules.brn (rules brain)\n";
    std::cout << "-usages                - Draw used units, structures, particles, etc.\n";
    std::cout << "\n\n";
    std::cout << "Examples (Windows)\n";
    std::cout << "------------------\n\n";
    std::cout << "Run windowed with resolution 1024x768:\n";
    std::cout << "d2tm.exe -windowed -screenWidth 1024 -screenHeight 768\n";
    std::cout << "\n\n";
    std::cout << "Run without any sounds and debugging enabled:\n";
    std::cout << "d2tm.exe -nosound -debug\n";
    std::cout << "\n\n";
}
