/**
 * @file texture_utils.cpp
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

#include "texture_utils.h"
#include "gameobjects/players/cPlayer.h"
#include "drawers/SDLDrawer.hpp"
#include "utils/Log.h"

Texture* createPlayerTextureFromIndexedSurfaceWithPalette(SDLDrawer *renderer, cPlayer* player, SDL_Surface* referenceSurface, int paletteIndexForTransparency) {
    d2tm_assert(player && "player must be given");
    if (!referenceSurface) {
        Logger::fatal(COMP_SDL3, "createPlayerTexture", "Required image is missing or was rejected (see earlier ERROR about palette or load failure), cannot create player texture.");
    }
    d2tm_assert(referenceSurface && "referenceSurface must be given");

    return renderer->createTextureFromIndexedSurfaceWithPalette(referenceSurface,
                                                                 paletteIndexForTransparency,
                                                                 player->getColors());
}

Texture* createTextureWithOwnColorsFromIndexedSurface(SDLDrawer *renderer, cPlayer*, SDL_Surface* referenceSurface, int paletteIndexForTransparency) {
    const SDL_Palette *palette = referenceSurface ? SDL_GetSurfacePalette(referenceSurface) : nullptr;
    if (!palette || palette->ncolors < 256) {
        Logger::fatal(COMP_SDL3, "createTexture", "Required image is missing or was rejected (see earlier ERROR about palette or load failure), cannot create texture.");
    }

    // "recolour" the house colour band with the colours the image already has there
    HouseColors ownColors;
    for (std::size_t i = 0; i < ownColors.size(); i++) {
        const SDL_Color &color = palette->colors[HouseColorPaletteStart + i];
        ownColors[i] = {color.r, color.g, color.b};
    }
    return renderer->createTextureFromIndexedSurfaceWithPalette(referenceSurface, paletteIndexForTransparency, ownColors);
}
