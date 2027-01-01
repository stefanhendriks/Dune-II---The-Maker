/**
 * @file SDLDrawer.hpp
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

class cRectangle;
#include "utils/Color.hpp"
#include "utils/HouseColors.h"

#include <map>
#include <memory>
#include <SDL3/SDL.h>
#include <stack>

class Texture;

class SDLDrawer {
public:
    SDLDrawer(SDL_Renderer *_renderer);
    virtual ~SDLDrawer();
    void renderSprite(Texture *src,int x, int y,Uint8 opacity = 255);
    void renderStrechSprite(Texture *src, cRectangle src_pos, cRectangle dest_pos, Uint8 opacity = 255, SDL_FlipMode flip = SDL_FLIP_NONE);
    // angle in degrees, clockwise, around the center of dest_pos
    void renderStrechSpriteRotated(Texture *src, cRectangle src_pos, cRectangle dest_pos, double angleDegrees, Uint8 opacity = 255);
    void renderStrechFullSprite(Texture *src, cRectangle dest_pos, Uint8 opacity = 255);
    void renderFromSurface(SDL_Surface *src, int x, int y,Uint8 opacity = 255);
    void renderTexture(SDL_Texture *tex, int x, int y, int w, int h, Uint8 opacity = 255);

    void renderRectFillColor(int x, int y, int width, int height, Uint8 r, Uint8 g, Uint8 b, unsigned char opacity=255);
    void renderRectFillColor(int x, int y, int width, int height, Color color);
    void renderRectFillColor(const cRectangle &rect, Color color, Uint8 opacity = 255);
    void renderRectColor(int x, int y, int width, int height, Uint8 r, Uint8 g, Uint8 b, unsigned char opacity=255);
    void renderRectColor(int x, int y, int width, int height, Color color);
    void renderRectColor(const cRectangle &rect, Uint8 r, Uint8 g, Uint8 b, unsigned char opacity=255);
    void renderRectColor(const cRectangle &rect, Color color, unsigned char opacity=255);

    void resetClippingFor();
    void setClippingFor(int topLeftX, int topLeftY, int bottomRightX, int bottomRightY);

    void setPixel(SDL_Surface *bmp, int x, int y, Color color);
    void renderClearToColor(Color color = Color{0,0,0,255});

    void gui_DrawRect(const cRectangle &rectangle, Color gui_colorWindow, Color gui_colorBorderLight, Color gui_colorBorderDark);
    void gui_DrawRectBorder(const cRectangle &rectangle, Color gui_colorBorderLight, Color gui_colorBorderDark);

    void renderLine(int x1, int y1, int x2, int y2, Color color);
    void renderDot(int x, int y, Color color, int size);

    bool isSurface8BitPaletted(SDL_Surface *bmp);

    void FillWithColor(SDL_Surface *src, Color color);

    SDL_Renderer *getRenderer() {
        return renderer;
    }

    Texture *createRenderTargetTexture(int width, int height);
    void beginDrawingToTexture(Texture* targetTexture);
    void endDrawingToTexture();
    Texture *createTextureFromIndexedSurfaceWithPalette(SDL_Surface *referenceSurface, int paletteIndexForTransparency, const HouseColors& houseColors);
private:
    void set_pixel(SDL_Surface *surface, int x, int y, Uint32 pixel_color);

    SDL_Renderer *renderer=nullptr;
    Uint32 transparentColorKey;
    void renderChangeColor(Color color);
    std::stack<SDL_Texture*> renderTargetStack;
};
