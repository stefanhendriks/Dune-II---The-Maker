/**
 * @file cKeyBindings.cpp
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

#include "cKeyBindings.h"
#include "utils/Log.h"

#include <algorithm>
#include <sstream>
#include <format>
#include <tuple>

void cKeyBindings::loadDefaults()
{
    // Global
    bind(eKeyAction::SCREENSHOT,          {SDL_SCANCODE_F11});
    bind(eKeyAction::TOGGLE_MUSIC,        {SDL_SCANCODE_M,   SDL_SCANCODE_MUTE});
    bind(eKeyAction::MUSIC_VOLUME_DOWN,   {SDL_SCANCODE_O,   SDL_SCANCODE_VOLUMEDOWN});
    bind(eKeyAction::MUSIC_VOLUME_UP,     {SDL_SCANCODE_P,   SDL_SCANCODE_VOLUMEUP});
    bind(eKeyAction::GAME_SPEED_UP,       {SDL_SCANCODE_KP_PLUS});
    bind(eKeyAction::GAME_SPEED_DOWN,     {SDL_SCANCODE_KP_MINUS});
    // Alt-modified
    bind(eKeyAction::TOGGLE_FULLSCREEN,   {SDL_SCANCODE_RETURN}, false, true,  false);
    bind(eKeyAction::TOGGLE_SCALING_MODE, {SDL_SCANCODE_L},      false, true,  false);
    bind(eKeyAction::TOGGLE_CHEAT,        {SDL_SCANCODE_C},      false, true,  false);

    // Map scrolling
    bind(eKeyAction::SCROLL_LEFT,         {SDL_SCANCODE_LEFT});
    bind(eKeyAction::SCROLL_RIGHT,        {SDL_SCANCODE_RIGHT});
    bind(eKeyAction::SCROLL_UP,           {SDL_SCANCODE_UP});
    bind(eKeyAction::SCROLL_DOWN,         {SDL_SCANCODE_DOWN});

    // Gameplay
    bind(eKeyAction::CENTER_ON_HOME,      {SDL_SCANCODE_H});
    bind(eKeyAction::CENTER_ON_STRUCTURE, {SDL_SCANCODE_C});
    bind(eKeyAction::ZOOM_RESET,          {SDL_SCANCODE_Z});
    bind(eKeyAction::SAVE_VIEWPORT_BOOKMARK_1, {SDL_SCANCODE_F1}, false, true, false);
    bind(eKeyAction::SAVE_VIEWPORT_BOOKMARK_2, {SDL_SCANCODE_F2}, false, true, false);
    bind(eKeyAction::SAVE_VIEWPORT_BOOKMARK_3, {SDL_SCANCODE_F3}, false, true, false);
    bind(eKeyAction::SAVE_VIEWPORT_BOOKMARK_4, {SDL_SCANCODE_F4}, false, true, false);
    bind(eKeyAction::SAVE_VIEWPORT_BOOKMARK_5, {SDL_SCANCODE_F5}, false, true, false);
    bind(eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_1, {SDL_SCANCODE_F1});
    bind(eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_2, {SDL_SCANCODE_F2});
    bind(eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_3, {SDL_SCANCODE_F3});
    bind(eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_4, {SDL_SCANCODE_F4});
    bind(eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_5, {SDL_SCANCODE_F5});
    bind(eKeyAction::TOGGLE_FPS,          {SDL_SCANCODE_F});
    bind(eKeyAction::TOGGLE_TIME_DISPLAY, {SDL_SCANCODE_BACKSLASH});
    bind(eKeyAction::OPEN_MENU,           {SDL_SCANCODE_ESCAPE});
    bind(eKeyAction::DEPLOY_UNIT,         {SDL_SCANCODE_D});
    bind(eKeyAction::SET_PRIMARY,         {SDL_SCANCODE_P});

    // Unit commands
    bind(eKeyAction::ATTACK_MODE,               {SDL_SCANCODE_LCTRL, SDL_SCANCODE_RCTRL});
    bind(eKeyAction::ADD_TO_SELECTION,          {SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT});
    bind(eKeyAction::REPAIR_UNIT,               {SDL_SCANCODE_R});
    bind(eKeyAction::RETURN_TO_BASE,            {SDL_SCANCODE_F});
    bind(eKeyAction::SEND_TO_REFINERY,          {SDL_SCANCODE_D});
    bind(eKeyAction::SELECT_SAME_TYPE_ON_MAP,   {SDL_SCANCODE_Z}, true, false, false);
    bind(eKeyAction::SELECT_SAME_TYPE_ON_SCREEN,{SDL_SCANCODE_Z}, false, false, true);
    bind(eKeyAction::SELECT_INFANTRY_ON_MAP,    {SDL_SCANCODE_I}, true, false, false);
    bind(eKeyAction::SELECT_INFANTRY_ON_SCREEN, {SDL_SCANCODE_I}, false, false, true);
    bind(eKeyAction::SELECT_WHEELS_ON_MAP,      {SDL_SCANCODE_W}, true, false, false);
    bind(eKeyAction::SELECT_WHEELS_ON_SCREEN,   {SDL_SCANCODE_W}, false, false, true);
    bind(eKeyAction::SELECT_TANKS_ON_MAP,       {SDL_SCANCODE_T}, true, false, false);
    bind(eKeyAction::SELECT_TANKS_ON_SCREEN,    {SDL_SCANCODE_T}, false, false, true);
    bind(eKeyAction::TRACK_UNIT,                {SDL_SCANCODE_T});
    bind(eKeyAction::SELECT_LAUNCHERS_ON_MAP,   {SDL_SCANCODE_L}, true, false, false);
    bind(eKeyAction::SELECT_LAUNCHERS_ON_SCREEN,{SDL_SCANCODE_L}, false, false, true);
    bind(eKeyAction::SELECT_HARVESTERS_ON_MAP,  {SDL_SCANCODE_H}, true, false, false);
    bind(eKeyAction::SELECT_HARVESTERS_ON_SCREEN,{SDL_SCANCODE_H}, false, false, true);
    bind(eKeyAction::SELECT_ATTACKING_ON_MAP,    {SDL_SCANCODE_A}, true, false, false);

    // Groups
    bind(eKeyAction::GROUP_1, {SDL_SCANCODE_1});
    bind(eKeyAction::GROUP_2, {SDL_SCANCODE_2});
    bind(eKeyAction::GROUP_3, {SDL_SCANCODE_3});
    bind(eKeyAction::GROUP_4, {SDL_SCANCODE_4});
    bind(eKeyAction::GROUP_5, {SDL_SCANCODE_5});
    bind(eKeyAction::GROUP_6, {SDL_SCANCODE_6});
    bind(eKeyAction::GROUP_ASSIGN_1, {SDL_SCANCODE_1}, true, false, false);
    bind(eKeyAction::GROUP_ASSIGN_2, {SDL_SCANCODE_2}, true, false, false);
    bind(eKeyAction::GROUP_ASSIGN_3, {SDL_SCANCODE_3}, true, false, false);
    bind(eKeyAction::GROUP_ASSIGN_4, {SDL_SCANCODE_4}, true, false, false);
    bind(eKeyAction::GROUP_ASSIGN_5, {SDL_SCANCODE_5}, true, false, false);
    bind(eKeyAction::GROUP_ASSIGN_6, {SDL_SCANCODE_6}, true, false, false);
    bind(eKeyAction::GROUP_ADDTOSEL_1, {SDL_SCANCODE_1}, false, false, true);
    bind(eKeyAction::GROUP_ADDTOSEL_2, {SDL_SCANCODE_2}, false, false, true);
    bind(eKeyAction::GROUP_ADDTOSEL_3, {SDL_SCANCODE_3}, false, false, true);
    bind(eKeyAction::GROUP_ADDTOSEL_4, {SDL_SCANCODE_4}, false, false, true);
    bind(eKeyAction::GROUP_ADDTOSEL_5, {SDL_SCANCODE_5}, false, false, true);
    bind(eKeyAction::GROUP_ADDTOSEL_6, {SDL_SCANCODE_6}, false, false, true);

    // Editor
    bind(eKeyAction::EDITOR_SAVE,     {SDL_SCANCODE_S}, true, false, false);
    bind(eKeyAction::EDITOR_ZOOM_IN,  {SDL_SCANCODE_PAGEUP});
    bind(eKeyAction::EDITOR_ZOOM_OUT, {SDL_SCANCODE_PAGEDOWN});
    bind(eKeyAction::EDITOR_DISPLAY_GRID, {SDL_SCANCODE_G});
    bind(eKeyAction::EDITOR_DISPLAY_AXES, {SDL_SCANCODE_A});
    bind(eKeyAction::EDITOR_UNDO,     {SDL_SCANCODE_Z}, true, false, false);
    bind(eKeyAction::EDITOR_REDO,     {SDL_SCANCODE_Y}, true, false, false);
    bind(eKeyAction::EDITOR_COPY,     {SDL_SCANCODE_C}, true, false, false);
    bind(eKeyAction::EDITOR_PASTE,    {SDL_SCANCODE_V}, true, false, false);
    bind(eKeyAction::EDITOR_CUT,      {SDL_SCANCODE_X}, true, false, false);

    // UI / menus
    bind(eKeyAction::MENU_BACK,    {SDL_SCANCODE_ESCAPE});
    bind(eKeyAction::MENU_CONFIRM, {SDL_SCANCODE_RETURN});
    bind(eKeyAction::MENU_CANCEL,  {SDL_SCANCODE_BACKSPACE});

    // Debug (all require Shift+Tab so they can't clash with plain/Alt-bound actions on the same F-key)
    bind(eKeyAction::DEBUG_TOGGLE_AI_FREEZE,     {SDL_SCANCODE_F1},  false, false, true, true);
    bind(eKeyAction::DEBUG_WIN,                  {SDL_SCANCODE_F2},  false, false, true, true);
    bind(eKeyAction::DEBUG_LOSE,                 {SDL_SCANCODE_F3},  false, false, true, true);
    bind(eKeyAction::DEBUG_GIVE_CREDITS,         {SDL_SCANCODE_F4},  false, false, true, true);
    bind(eKeyAction::DEBUG_DESTROY_AT_CURSOR,    {SDL_SCANCODE_F7},  false, false, true, true);
    bind(eKeyAction::DEBUG_REVEAL_MAP,           {SDL_SCANCODE_F5},  false, false, true, true);
    bind(eKeyAction::DEBUG_DAMAGE_AT_CURSOR,     {SDL_SCANCODE_F10}, false, false, true, true);
    bind(eKeyAction::DEBUG_KILL_CARRYALLS,       {SDL_SCANCODE_F6},  false, false, true, true);
    bind(eKeyAction::DEBUG_SPAWN_ORNITHOPTER,    {SDL_SCANCODE_F8},  false, false, true, true);
    bind(eKeyAction::DEBUG_SPAWN_WORM,           {SDL_SCANCODE_F9},  false, false, true, true);
    bind(eKeyAction::DEBUG_CLEAR_SHROUD_AT_CURSOR, {SDL_SCANCODE_F12}, false, false, true, true);
    bind(eKeyAction::DEBUG_SWITCH_PLAYER_0,      {SDL_SCANCODE_0}, false, false, false, true);
    bind(eKeyAction::DEBUG_SWITCH_PLAYER_1,      {SDL_SCANCODE_1}, false, false, false, true);
    bind(eKeyAction::DEBUG_SWITCH_PLAYER_2,      {SDL_SCANCODE_2}, false, false, false, true);
    bind(eKeyAction::DEBUG_SWITCH_PLAYER_3,      {SDL_SCANCODE_3}, false, false, false, true);
}

const std::vector<std::pair<std::string, eKeyAction>>& cKeyBindings::getActionTable()
{
    static const std::vector<std::pair<std::string, eKeyAction>> TABLE = {
        {"SCREENSHOT",                eKeyAction::SCREENSHOT},
        {"TOGGLE_MUSIC",              eKeyAction::TOGGLE_MUSIC},
        {"MUSIC_VOLUME_DOWN",         eKeyAction::MUSIC_VOLUME_DOWN},
        {"MUSIC_VOLUME_UP",           eKeyAction::MUSIC_VOLUME_UP},
        {"GAME_SPEED_UP",             eKeyAction::GAME_SPEED_UP},
        {"GAME_SPEED_DOWN",           eKeyAction::GAME_SPEED_DOWN},
        {"TOGGLE_FULLSCREEN",         eKeyAction::TOGGLE_FULLSCREEN},
        {"TOGGLE_SCALING_MODE",       eKeyAction::TOGGLE_SCALING_MODE},
        {"TOGGLE_CHEAT",              eKeyAction::TOGGLE_CHEAT},
        {"SCROLL_LEFT",               eKeyAction::SCROLL_LEFT},
        {"SCROLL_RIGHT",              eKeyAction::SCROLL_RIGHT},
        {"SCROLL_UP",                 eKeyAction::SCROLL_UP},
        {"SCROLL_DOWN",               eKeyAction::SCROLL_DOWN},
        {"CENTER_ON_HOME",            eKeyAction::CENTER_ON_HOME},
        {"CENTER_ON_STRUCTURE",       eKeyAction::CENTER_ON_STRUCTURE},
        {"ZOOM_RESET",                eKeyAction::ZOOM_RESET},
        {"SAVE_VIEWPORT_BOOKMARK_1",  eKeyAction::SAVE_VIEWPORT_BOOKMARK_1},
        {"SAVE_VIEWPORT_BOOKMARK_2",  eKeyAction::SAVE_VIEWPORT_BOOKMARK_2},
        {"SAVE_VIEWPORT_BOOKMARK_3",  eKeyAction::SAVE_VIEWPORT_BOOKMARK_3},
        {"SAVE_VIEWPORT_BOOKMARK_4",  eKeyAction::SAVE_VIEWPORT_BOOKMARK_4},
        {"SAVE_VIEWPORT_BOOKMARK_5",  eKeyAction::SAVE_VIEWPORT_BOOKMARK_5},
        {"JUMP_TO_VIEWPORT_BOOKMARK_1", eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_1},
        {"JUMP_TO_VIEWPORT_BOOKMARK_2", eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_2},
        {"JUMP_TO_VIEWPORT_BOOKMARK_3", eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_3},
        {"JUMP_TO_VIEWPORT_BOOKMARK_4", eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_4},
        {"JUMP_TO_VIEWPORT_BOOKMARK_5", eKeyAction::JUMP_TO_VIEWPORT_BOOKMARK_5},
        {"TOGGLE_FPS",                eKeyAction::TOGGLE_FPS},
        {"TOGGLE_TIME_DISPLAY",       eKeyAction::TOGGLE_TIME_DISPLAY},
        {"OPEN_MENU",                 eKeyAction::OPEN_MENU},
        {"DEPLOY_UNIT",               eKeyAction::DEPLOY_UNIT},
        {"SET_PRIMARY",               eKeyAction::SET_PRIMARY},
        {"ATTACK_MODE",               eKeyAction::ATTACK_MODE},
        {"ADD_TO_SELECTION",          eKeyAction::ADD_TO_SELECTION},
        {"REPAIR",                    eKeyAction::REPAIR_UNIT},
        {"RETURN_TO_BASE",            eKeyAction::RETURN_TO_BASE},
        {"SEND_TO_REFINERY",          eKeyAction::SEND_TO_REFINERY},
        {"SELECT_SAME_TYPE_ON_MAP",   eKeyAction::SELECT_SAME_TYPE_ON_MAP},
        {"SELECT_SAME_TYPE_ON_SCREEN",eKeyAction::SELECT_SAME_TYPE_ON_SCREEN},
        {"SELECT_INFANTRY_ON_MAP",    eKeyAction::SELECT_INFANTRY_ON_MAP},
        {"SELECT_INFANTRY_ON_SCREEN", eKeyAction::SELECT_INFANTRY_ON_SCREEN},
        {"SELECT_WHEELS_ON_MAP",      eKeyAction::SELECT_WHEELS_ON_MAP},
        {"SELECT_WHEELS_ON_SCREEN",   eKeyAction::SELECT_WHEELS_ON_SCREEN},
        {"SELECT_TANKS_ON_MAP",       eKeyAction::SELECT_TANKS_ON_MAP},
        {"SELECT_TANKS_ON_SCREEN",    eKeyAction::SELECT_TANKS_ON_SCREEN},
        {"TRACK_UNIT",                eKeyAction::TRACK_UNIT},
        {"SELECT_LAUNCHERS_ON_MAP",   eKeyAction::SELECT_LAUNCHERS_ON_MAP},
        {"SELECT_LAUNCHERS_ON_SCREEN",eKeyAction::SELECT_LAUNCHERS_ON_SCREEN},
        {"SELECT_HARVESTERS_ON_MAP",  eKeyAction::SELECT_HARVESTERS_ON_MAP},
        {"SELECT_HARVESTERS_ON_SCREEN",eKeyAction::SELECT_HARVESTERS_ON_SCREEN},
        {"SELECT_ATTACKING_ON_MAP",   eKeyAction::SELECT_ATTACKING_ON_MAP},
        {"GROUP_1",                   eKeyAction::GROUP_1},
        {"GROUP_2",                   eKeyAction::GROUP_2},
        {"GROUP_3",                   eKeyAction::GROUP_3},
        {"GROUP_4",                   eKeyAction::GROUP_4},
        {"GROUP_5",                   eKeyAction::GROUP_5},
        {"GROUP_6",                   eKeyAction::GROUP_6},
        {"GROUP_ASSIGN_1",            eKeyAction::GROUP_ASSIGN_1},
        {"GROUP_ASSIGN_2",            eKeyAction::GROUP_ASSIGN_2},
        {"GROUP_ASSIGN_3",            eKeyAction::GROUP_ASSIGN_3},
        {"GROUP_ASSIGN_4",            eKeyAction::GROUP_ASSIGN_4},
        {"GROUP_ASSIGN_5",            eKeyAction::GROUP_ASSIGN_5},
        {"GROUP_ASSIGN_6",            eKeyAction::GROUP_ASSIGN_6},
        {"GROUP_ADDTOSEL_1",          eKeyAction::GROUP_ADDTOSEL_1},
        {"GROUP_ADDTOSEL_2",          eKeyAction::GROUP_ADDTOSEL_2},
        {"GROUP_ADDTOSEL_3",          eKeyAction::GROUP_ADDTOSEL_3},
        {"GROUP_ADDTOSEL_4",          eKeyAction::GROUP_ADDTOSEL_4},
        {"GROUP_ADDTOSEL_5",          eKeyAction::GROUP_ADDTOSEL_5},
        {"GROUP_ADDTOSEL_6",          eKeyAction::GROUP_ADDTOSEL_6},
        {"EDITOR_SAVE",               eKeyAction::EDITOR_SAVE},
        {"EDITOR_ZOOM_IN",            eKeyAction::EDITOR_ZOOM_IN},
        {"EDITOR_ZOOM_OUT",           eKeyAction::EDITOR_ZOOM_OUT},
        {"EDITOR_DISPLAY_GRID",       eKeyAction::EDITOR_DISPLAY_GRID},
        {"EDITOR_DISPLAY_AXES",       eKeyAction::EDITOR_DISPLAY_AXES},
        {"EDITOR_UNDO",               eKeyAction::EDITOR_UNDO},
        {"EDITOR_REDO",               eKeyAction::EDITOR_REDO},
        {"EDITOR_COPY",               eKeyAction::EDITOR_COPY},
        {"EDITOR_PASTE",              eKeyAction::EDITOR_PASTE},
        {"EDITOR_CUT",                eKeyAction::EDITOR_CUT},
        {"MENU_BACK",                 eKeyAction::MENU_BACK},
        {"MENU_CONFIRM",              eKeyAction::MENU_CONFIRM},
        {"MENU_CANCEL",               eKeyAction::MENU_CANCEL},
        {"DEBUG_WIN",                 eKeyAction::DEBUG_WIN},
        {"DEBUG_LOSE",                eKeyAction::DEBUG_LOSE},
        {"DEBUG_GIVE_CREDITS",        eKeyAction::DEBUG_GIVE_CREDITS},
        {"DEBUG_DESTROY_AT_CURSOR",   eKeyAction::DEBUG_DESTROY_AT_CURSOR},
        {"DEBUG_REVEAL_MAP",          eKeyAction::DEBUG_REVEAL_MAP},
        {"DEBUG_DAMAGE_AT_CURSOR",    eKeyAction::DEBUG_DAMAGE_AT_CURSOR},
        {"DEBUG_KILL_CARRYALLS",      eKeyAction::DEBUG_KILL_CARRYALLS},
        {"DEBUG_SPAWN_ORNITHOPTER",   eKeyAction::DEBUG_SPAWN_ORNITHOPTER},
        {"DEBUG_SPAWN_WORM",          eKeyAction::DEBUG_SPAWN_WORM},
        {"DEBUG_CLEAR_SHROUD_AT_CURSOR", eKeyAction::DEBUG_CLEAR_SHROUD_AT_CURSOR},
        {"DEBUG_SWITCH_PLAYER_0",     eKeyAction::DEBUG_SWITCH_PLAYER_0},
        {"DEBUG_SWITCH_PLAYER_1",     eKeyAction::DEBUG_SWITCH_PLAYER_1},
        {"DEBUG_SWITCH_PLAYER_2",     eKeyAction::DEBUG_SWITCH_PLAYER_2},
        {"DEBUG_SWITCH_PLAYER_3",     eKeyAction::DEBUG_SWITCH_PLAYER_3},
        {"DEBUG_TOGGLE_AI_FREEZE",    eKeyAction::DEBUG_TOGGLE_AI_FREEZE},
    };
    return TABLE;
}

void cKeyBindings::loadFromSection(const cSection &section)
{
    // When a key is found in the section, only the scancode(s) are updated.
    // Modifier requirements (requireCtrl/requireAlt/requireShift) are preserved from loadDefaults().
    for (auto &[name, action] : getActionTable()) {
        if (section.hasValue(name)) {
            std::string value = section.getStringValue(name);
            s_KeyBinding parsed = parseBinding(value);
            if (!parsed.keys.empty()) {
                m_bindings[action] = parsed;
            } else {
                Logger::warn(COMP_INIT, "[KEYS]", "No valid key found for action '{}' (value: '{}'), keeping default", name, value);
            }
        }
    }
    checkForClashes();
}

void cKeyBindings::checkForClashes() const
{
    std::map<eKeyAction, std::string> nameOf;
    for (auto &[name, action] : getActionTable()) {
        nameOf[action] = name;
    }

    // Build map: (scancode, ctrl, alt, shift, tab) -> action names that share it
    std::map<std::tuple<SDL_Scancode, bool, bool, bool, bool>, std::vector<std::string>> keyMap;
    for (auto &[action, binding] : m_bindings) {
        std::string name = nameOf.count(action) ? nameOf.at(action) : std::to_string(static_cast<int>(action));
        for (SDL_Scancode sc : binding.keys) {
            keyMap[{sc, binding.requireCtrl, binding.requireAlt, binding.requireShift, binding.requireTab}].push_back(name);
        }
    }

    for (auto &[key, names] : keyMap) {
        if (names.size() < 2) continue;
        auto [sc, ctrl, alt, shift, tab] = key;
        std::string modifiers;
        if (ctrl)  modifiers += "Ctrl+";
        if (alt)   modifiers += "Alt+";
        if (shift) modifiers += "Shift+";
        if (tab)   modifiers += "Tab+";
        std::string nameList;
        for (size_t i = 0; i < names.size(); ++i) {
            if (i > 0) nameList += ", ";
            nameList += names[i];
        }
        Logger::warn(COMP_INIT, "[KEYS]", "Key clash: {}{} is bound to multiple actions: {}", modifiers, SDL_GetScancodeName(sc), nameList);
    }
}

bool cKeyBindings::matches(const std::bitset<SDL_SCANCODE_COUNT> &keys, const s_KeysCombo &combo, eKeyAction action) const
{
    auto it = m_bindings.find(action);
    if (it == m_bindings.end()) return false;

    const s_KeyBinding &binding = it->second;

    if (binding.requireCtrl  && !combo.ctrlPressed)  return false;
    if (binding.requireAlt   && !combo.altPressed)   return false;
    if (binding.requireShift && !combo.shiftPressed)  return false;
    if (binding.requireTab   && !combo.tabPressed)    return false;

    // A binding that doesn't require a modifier must not fire when that modifier is active,
    // unless the modifier key itself is one of the binding's keys (e.g. ATTACK_MODE uses LCTRL as its key).
    auto keysContain = [&](SDL_Scancode sc1, SDL_Scancode sc2) {
        for (SDL_Scancode sc : binding.keys) {
            if (sc == sc1 || sc == sc2) return true;
        }
        return false;
    };
    if (!binding.requireCtrl  && combo.ctrlPressed  && !keysContain(SDL_SCANCODE_LCTRL,  SDL_SCANCODE_RCTRL))  return false;
    if (!binding.requireAlt   && combo.altPressed   && !keysContain(SDL_SCANCODE_LALT,   SDL_SCANCODE_RALT))   return false;
    if (!binding.requireShift && combo.shiftPressed && !keysContain(SDL_SCANCODE_LSHIFT, SDL_SCANCODE_RSHIFT)) return false;
    if (!binding.requireTab   && combo.tabPressed   && !keysContain(SDL_SCANCODE_TAB,     SDL_SCANCODE_TAB))   return false;

    for (SDL_Scancode sc : binding.keys) {
        if (sc >= 0 && sc < SDL_SCANCODE_COUNT && keys.test(static_cast<size_t>(sc))) {
            return true;
        }
    }
    return false;
}

const s_KeyBinding *cKeyBindings::getBinding(eKeyAction action) const
{
    auto it = m_bindings.find(action);
    if (it == m_bindings.end()) return nullptr;
    return &it->second;
}

bool cKeyBindings::containsActionKey(const std::bitset<SDL_SCANCODE_COUNT> &keys, eKeyAction action) const
{
    auto it = m_bindings.find(action);
    if (it == m_bindings.end()) return false;

    for (SDL_Scancode sc : it->second.keys) {
        if (sc >= 0 && sc < SDL_SCANCODE_COUNT && keys.test(static_cast<size_t>(sc))) {
            return true;
        }
    }
    return false;
}

void cKeyBindings::bind(eKeyAction action, std::initializer_list<SDL_Scancode> keys,
                        bool requireCtrl, bool requireAlt, bool requireShift, bool requireTab)
{
    m_bindings[action] = s_KeyBinding{std::vector<SDL_Scancode>(keys), requireCtrl, requireAlt, requireShift, requireTab};
}

s_KeyBinding cKeyBindings::parseBinding(const std::string &value)
{
    s_KeyBinding binding;
    std::istringstream ss(value);
    std::string token;
    while (std::getline(ss, token, ',')) {
        // trim whitespace
        auto start = token.find_first_not_of(" \t");
        auto end   = token.find_last_not_of(" \t");
        if (start == std::string::npos) continue;
        token = token.substr(start, end - start + 1);

        // Check for modifier tokens (case-insensitive)
        std::string lower = token;
        std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);
        if      (lower == "alt")   { binding.requireAlt   = true; }
        else if (lower == "ctrl")  { binding.requireCtrl  = true; }
        else if (lower == "shift") { binding.requireShift = true; }
        else if (lower == "tab")   { binding.requireTab   = true; }
        else {
            SDL_Scancode sc = SDL_GetScancodeFromName(token.c_str());
            if (sc != SDL_SCANCODE_UNKNOWN) {
                binding.keys.push_back(sc);
            } else {
                Logger::warn(COMP_INIT, "[KEYS]", "Unknown SDL scancode name: '{}'", token);
            }
        }
    }
    return binding;
}
