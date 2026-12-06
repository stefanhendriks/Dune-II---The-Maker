/**
 * @file cDataPack.hpp
 *
 * Dune 2 - The Maker
 *
 * original @author Mira.
 * This modified file is now for Stefan Hendriks & the D2TM Team
 * 
 * @www http://www.dune2themaker.com
 * @copyright Copyright (c) 2002 - 2026 Stefan Hendriks and contributors
 * @license This software is released under the MIT License. See LICENSE.md.
 *
 * Note: Dune 2 is a trademark of Westwood Studios/Electronic Arts.
 *
 * This is a non-commercial educational project.
 */

#pragma once

#include <SDL3_mixer/SDL_mixer.h>
#include <string>
#include <memory>
#include <optional>
#include <SDL3/SDL.h>
#include <unordered_map>
#include <vector>

// **********************
//
// DataPack
//
// A DataPack is composed by an header and data
//
// The header is organized like this
// - title: on 4 bytes
// - number of files: on 2 bytes (uint16_t)
// One line for each file that contains
// - its identifier on 40 bytes
// - its extension on 4 bytes
// - its position in the data : offset on 4 bytes (uint32_t)
// - the size of the file : sizeFile on 4 bytes (uint32_t)
//
// Data are organized like this
// file0 offset: 0          to    0+sizeFile0 <-- offset1
// file1 offset: offset1    to    offset1 + sizeFile1 <--- offset2
// file2 offset: offset2    to    offset2 + sizeFile2 <--- offset3
// file3 offset: offset3    to    offset3 + sizeFile3 <--- offset4
// ...
//
// **********************

class ReaderPack;

// Number of colours an indexed (8 bit) image must have in its palette to be usable as a texture.
constexpr int REQUIRED_INDEXED_PALETTE_COLORS = 256;

// True when the surface is an indexed image with a palette of fewer than 256 colours (such an image is rejected).
bool hasIncompleteIndexedPalette(const SDL_Surface *surface);

class DataPack {
public:
    // read pack packName and load it on memory; mixer required for audio loading
    DataPack(const std::string &packName, MIX_Mixer *mixer);
    ~DataPack();
    // return a surface from his index in pack
    SDL_Surface *getSurface(int index);
    // return a surface from his name
    SDL_Surface *getSurface(const std::string &name);
    // return index of a surface or audio
    int getIndexFromName(const std::string &name) const;
    // return audio from his index in pack (music or sfx)
    MIX_Audio *getAudio(int index);
    // return audio from his name
    MIX_Audio *getAudio(const std::string &name);
    // contents of a text entry (extension txt, UTF-8) from its name; nullopt if unknown or not a text entry
    std::optional<std::string> getText(const std::string &name) const;
    // name of every file in the pack, in index order
    std::vector<std::string> getNames() const;
    // for debug
    void displayPackFile();
    int getNumberOfFile() const;
private:
    std::unique_ptr<ReaderPack> reader;
    MIX_Mixer *m_mixer = nullptr;
    std::unordered_map<int, SDL_Surface *> surfaceCache;
    std::unordered_map<int, MIX_Audio *> audioCache;
};
