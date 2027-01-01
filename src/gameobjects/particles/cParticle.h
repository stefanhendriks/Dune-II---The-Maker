/**
 * @file cParticle.h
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
#include "utils/common.h"
#include "gameobjects/particles/cParticleInfos.h"

#include <map>
#include <memory>
#include <tuple>

class Texture;
struct sGameServices;
class cGameObjectContext;
class cInfoContext;
class SDLDrawer;
class Graphics;

class cParticle {
public:
    cParticle();
    ~cParticle();

    void serviceInit(sGameServices* services);

    // Factory methods
    static int create(long x, long y, int iType, int iHouse, int iFrame,
                      cGameObjectContext* objects, cInfoContext* info, int iUnitID = -1);
    // resets the particle system (frees all particles textures colored for houses)
    static void reset();

    void init();

    void draw();

    bool isWithinViewport(const cRectangle &viewport) const;

    void thinkFast();

    bool isValid() const;
    RenderLayerParticle getLayer();

    void bindToUnit(int unitID);

    void die();

    void addPosX(float d);
    void addPosY(float d);
    void setPos(float newX, float newY);

    // a hidden particle keeps thinking (and moving), but is not drawn
    void setHidden(bool hidden) { m_hidden = hidden; }
    bool isHidden() const { return m_hidden; }

    // draws the frame mirrored across the direction it faces (for 8 facing muzzle flashes)
    void setMirrored(bool mirrored) { m_mirrored = mirrored; }

    /**
     * 'fastThink' based. Each tick is 5 ms
     * @return
     */
    int getTimerDeadInTicks() {
        return TIMER_dead;
    }

private:
    int getFrameWidth();
    int getFrameHeight();

    s_ParticleInfo &getParticleInfo() const;

    // x and y position to draw (absolute numbers).
    // This is the 'center' of a particle from a drawing perspective. Meaning the center of the
    // bitmap rendered is at this x,y coordinate
    float x, y;

    // the actual position + dimensions of particle
    std::unique_ptr<cRectangle> dimensions;

    int iType;

    // used or not:
    bool bAlive;        // alive
    bool m_hidden = false;
    bool m_mirrored = false;

    // Drawing effects
    Texture *bmp;          // pointer to bitmap to draw (not owner of bitmap)
    int iAlpha;             // alpha

    int frameIndex;         // frame to draw

    // TIMERS
    int TIMER_frame;    // frame animation timers (when < 0, next frame, etc)
    // when TIMER_dead < 0, the last frame lets this thing die

    int TIMER_dead;     // when > -1, this timer will determine when the particle dies

    int iHousePal;      // when specified, use this palette for drawing (and its an 8 bit picture then!)

    int drawXBmpOffset;
    int drawYBmpOffset;

    bool oldParticle;

    sGameServices* m_services = nullptr;
    SDLDrawer* m_renderer = nullptr;
    Graphics* m_gfxdata = nullptr;

    int boundUnitID;
    int boundParticleID; // when particles are 'tied together'

    int draw_x() const;

    int draw_y() const;

    void init(const s_ParticleInfo &particleInfo);
    void think_position();
    void think_new();
    bool isUsingAlphaChannel() const;

    void recreateDimensions();
    void recolorForHouseIfGiven();
    cParticle& getBoundParticle();

    static std::map<std::pair<TextureID, int>, Texture*> particleTextureCache;
};
