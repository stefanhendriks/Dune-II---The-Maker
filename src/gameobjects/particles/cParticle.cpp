/**
 * @file cParticle.cpp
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

#include "cParticle.h"
#include "utils/Log.h"
#include "utils/RNG.hpp"
#include "utils/texture_utils.h"
#include "include/sGameServices.h"
#include "gameobjects/particles/cParticles.h"
#include "drawers/SDLDrawer.hpp"
#include "gameobjects/map/cMapCamera.h"
#include "gameobjects/players/cPlayer.h"
#include "gameobjects/players/cPlayers.h"
#include "utils/Graphics.hpp"
#include "utils/d2tm_math.h"
#include "gameobjects/particles/cParticleInfos.h"
#include "gameobjects/particles/cParticles.h"
#include "gameobjects/units/cUnits.h"
#include "context/cInfoContext.h"
#include "context/cGameObjectContext.h"
#include "context/GameContext.hpp"
#include "context/GraphicsContext.hpp"
#include "include/Texture.hpp"

#include <SDL3/SDL.h>
#include <iostream>

std::map<std::pair<TextureID, int>, Texture*> cParticle::particleTextureCache = {};

namespace {

// Muzzle flashes show the frame of the facing they are created with, and fade in and out
bool isMuzzleFlash(int type)
{
    return type == D2TM_PARTICLE_TANKSHOOT || type == D2TM_PARTICLE_SIEGESHOOT || type == D2TM_PARTICLE_HARKONNEN_GUNNERSHOOT;
}

} // namespace

cParticle::cParticle()
{
    dimensions = nullptr;
    init();
}

cParticle::~cParticle()
{
    bmp = nullptr;
    dimensions.reset();
}

void cParticle::serviceInit(sGameServices* services)
{
    m_services = services;
    d2tm_assert(m_services != nullptr);
    m_renderer = m_services->ctx->getSDLDrawer();
    d2tm_assert(m_renderer != nullptr);
    m_gfxdata = m_services->ctx->getGraphicsContext()->gfxdata.get();
    d2tm_assert(m_gfxdata != nullptr);
}

void cParticle::reset()
{
    for (auto & [key, texture] : particleTextureCache) {
        if (texture) {
            delete texture;
        }
    }
    particleTextureCache.clear();
}

void cParticle::init()
{
    boundUnitID = -1;
    boundParticleID = -1;
    oldParticle = true;
    m_mirrored = false;
    bAlive = false;         // alive (if yes, it is in use, if not it can be used)
    iAlpha = -1;            // alpha number

    x = 0;
    y = 0;              // x and y position to draw (absolute numbers)
    frameIndex = 0;
    iType = 0;          // type
    bmp = nullptr;
    drawXBmpOffset = drawYBmpOffset = 0;

    iHousePal = -1;     // when specified, use this palette for drawing (and its an 8 bit picture then!)

    // TIMERS
    TIMER_frame = 0;    // frame animation timers (when < 0, next frame, etc)
    // when TIMER_dead < 0, the last frame lets this thing die

    TIMER_dead = 0;     // when > -1, this timer will determine when the thing dies

    dimensions.reset();
}

bool cParticle::isValid() const {
    return bAlive;
}

int cParticle::draw_x() const {
    return m_services->mapCamera->getWindowXPositionWithOffset(x, drawXBmpOffset);
}

int cParticle::draw_y() const {
    return m_services->mapCamera->getWindowYPositionWithOffset(y, drawYBmpOffset);
}

/**
 * Poor man solution to frequently update the dimensions, better would be using events?
 * (onMove, onViewportMove, onViewportZoom?)
 */
void cParticle::think_position()
{
    if (boundUnitID > -1) {
        cUnit *pUnit = m_services->objects->getUnit(boundUnitID);
        if (!pUnit->isValid()) {
            bindToUnit(-1);
        }
    }

    // keep updating dimensions
    dimensions->move(draw_x(), draw_y());
    if (m_services->mapCamera) {
        dimensions->resize(m_services->mapCamera->factorZoomLevel(getFrameWidth()),
                           m_services->mapCamera->factorZoomLevel(getFrameHeight()));
    }
}

// draw
void cParticle::draw()
{
    if (bmp == nullptr) {
        Logger::warn(COMP_PARTICLE, "cParticle::draw", "bmp is null for particle type [{}], iHousePal [{}], iAlpha [{}]", iType, iHousePal, iAlpha);
        return;
    }

    const s_ParticleInfo &particleInfo = getParticleInfo();
    int frameWidth = getFrameWidth();
    int frameHeight = getFrameHeight();

    // create proper sized bitmap
    int bmp_width = m_services->mapCamera->factorZoomLevel(frameWidth);
    int bmp_height = m_services->mapCamera->factorZoomLevel(frameHeight);

    int drawX = draw_x();
    int drawY = draw_y();

    cRectangle src = { (frameWidth * frameIndex), 0, frameWidth, frameHeight};
    cRectangle dest= { drawX, drawY, bmp_width, bmp_height};

    SDL_FlipMode flip = SDL_FLIP_NONE;
    if (m_mirrored) {
        // frames 2 and 6 face up and down, the others (mostly) sideways
        flip = (frameIndex == 2 || frameIndex == 6) ? SDL_FLIP_HORIZONTAL : SDL_FLIP_VERTICAL;
    }

    if (isUsingAlphaChannel()) {
        if (particleInfo.usesAdditiveBlending) {
            m_renderer->renderStrechSprite(bmp, src, dest,iAlpha, flip);
        }
        else {
            m_renderer->renderStrechSprite(bmp, src, dest,iAlpha, flip);
        }
    }
    else {
        m_renderer->renderStrechSprite(bmp, src, dest,255, flip);
    }
}

s_ParticleInfo &cParticle::getParticleInfo() const {
    s_ParticleInfo &particleInfo = m_services->info->getParticleInfo(iType);
    return particleInfo;
}

bool cParticle::isUsingAlphaChannel() const {
    return iAlpha > -1 && iAlpha < 255;
}

bool cParticle::isWithinViewport(const cRectangle &viewport) const {
    return dimensions->isOverlapping(viewport);
}

// called every 5 ms
void cParticle::thinkFast()
{
    think_position();

    if (!oldParticle) {
        // new thinking
        think_new();
        return;
    }

    // old way
    const s_ParticleInfo &info = getParticleInfo();

    if (iType == D2TM_PARTICLE_OBJECT_BOOM01 ||iType == D2TM_PARTICLE_OBJECT_BOOM02 ||
            iType == D2TM_PARTICLE_OBJECT_BOOM03) {
        TIMER_frame++;

        if (TIMER_frame > 0) {
            TIMER_frame = 0;

            iAlpha -= info.fadeStep;

            if (iAlpha < info.dieAlpha) {
                die();
                return;
            }
        }
    }

    if (iType == D2TM_PARTICLE_CARRYPUFF) {
        TIMER_frame--;

        if (TIMER_frame < 0) {
            frameIndex++;
            TIMER_frame = info.frameDelay;
            if (info.frameDelayRandom > 0) {
                TIMER_frame += RNG::rnd(info.frameDelayRandom);
            }

            if (frameIndex > info.lastAnimFrame) {
                die();
                return;
            }

            iAlpha -= info.fadeStep;
        }
    }

    // move
    if (iType == D2TM_PARTICLE_MOVE || iType == D2TM_PARTICLE_ATTACK) {
        TIMER_frame--;

        if (TIMER_frame < 0) {
            TIMER_frame = info.frameDelay;
            frameIndex++;
        }

        if (frameIndex > info.lastAnimFrame) {
            iAlpha -= info.fadeStep;
            frameIndex = info.holdFrame;

            if (iAlpha < info.dieAlpha) {
                die();
                return;
            }
        }

        return;
    }

    if (iType == D2TM_PARTICLE_SIEGEDIE) {
        TIMER_frame--;

        if (TIMER_frame < 0) {
            frameIndex++;

            if (frameIndex > info.lastAnimFrame) {
                frameIndex = info.holdFrame;
                iAlpha -= info.fadeStep;

                if (iAlpha < info.dieAlpha) {
                    die();
                    return;
                }

                TIMER_frame = info.getFadeDelay();
            }
            else {
                TIMER_frame = info.frameDelay;
            }
        }
    }

    if (iType == D2TM_PARTICLE_EXPLOSION_TRIKE) {
        TIMER_frame--;
        if (TIMER_frame < 0) {
            iAlpha -= info.fadeStep;
            TIMER_frame = info.frameDelay;

            if (frameIndex < 1 && iAlpha < info.nextFrameBelowAlpha)
                frameIndex++;

            if (frameIndex >= 1 && iAlpha < info.dieAlpha) {
                die();
                return;
            }
        }
    }

    if (iType == D2TM_PARTICLE_SMOKE || iType == D2TM_PARTICLE_SMOKE_SHADOW) {
        TIMER_frame--;
        TIMER_dead--;

        // particle is not yet going to die, and still not at its maximum opacity, make it fade-in
        // (the shadow remains at 128 alpha, never fully opaque)
        if (TIMER_dead > 0 && iAlpha < info.fadeInMaxAlpha) {
            iAlpha += info.fadeInStep;
        }

        // animation timer
        if (TIMER_frame < 0) {
            TIMER_frame = info.frameDelay;
            frameIndex++;

            if (frameIndex >= info.frameCount) {
                frameIndex = 0;
            }

            // make it fade-out at the speed we animate
            if (TIMER_dead < 0) {
                TIMER_dead = -1;
                iAlpha -= info.fadeStep;

                if (iAlpha < info.dieAlpha) {
                    die();
                    return;
                }
            }
        }
        return;
    }

    if (iType == D2TM_PARTICLE_TRACK_DIA || iType == D2TM_PARTICLE_TRACK_HOR ||
            iType == D2TM_PARTICLE_TRACK_VER || iType == D2TM_PARTICLE_TRACK_DIA2) {
        TIMER_frame--;
        TIMER_dead--;
        if (TIMER_frame < 0) {
            TIMER_frame = info.frameDelay;
            if (RNG::rnd(100) < info.wearChance && iAlpha > info.wearMinAlpha)
                iAlpha--;

            if (TIMER_dead > 0) {
                if (iAlpha < info.fadeInMaxAlpha)
                    iAlpha += info.fadeInStep;

            }
            else {
                // its dying
                if (iAlpha > info.dieAlpha) {
                    iAlpha -= info.fadeStep;
                }
                else {
                    die();
                }

            }
        }
    }

    if (iType == D2TM_PARTICLE_BULLET_PUF) {
        TIMER_frame--;

        if (TIMER_frame < 0) {
            TIMER_frame = info.frameDelay;

            frameIndex++;

            if (frameIndex > info.lastAnimFrame) {
                die();
            }
        }

    }

    if (iType == D2TM_PARTICLE_DEADINF01 || iType == D2TM_PARTICLE_DEADINF02 || iType == D2TM_PARTICLE_DEADINF03) {
        TIMER_frame--;
        TIMER_dead--;

        if (TIMER_frame < 0) {
            if (TIMER_dead < 0) {
                TIMER_dead = -1;
                iAlpha -= info.fadeStep;

                if (iAlpha < info.dieAlpha) {
                    die();
                }

            }

            TIMER_frame = info.frameDelay;
        }

    }

    if (iType == D2TM_PARTICLE_EXPLOSION_ROCKET_SMALL) {
        TIMER_frame--;

        if (TIMER_frame < 0) {
            TIMER_frame = info.frameDelay;

            frameIndex++;


            if (frameIndex > info.lastAnimFrame) {
                frameIndex = info.holdFrame;

                iAlpha -= info.fadeStep;

                if (iAlpha < info.dieAlpha) {
                    die();
                }
            }
        }
    }

    // normal rocket explosion (of launchers)
    if (iType == D2TM_PARTICLE_EXPLOSION_ROCKET) {
        TIMER_frame--;

        if (TIMER_frame < 0) {
            TIMER_frame = info.frameDelay;

            frameIndex++;

            if (frameIndex > info.lastAnimFrame) {
                frameIndex = info.holdFrame;

                iAlpha -= info.fadeStep;

                if (iAlpha < info.dieAlpha) {
                    die();
                }
            }
        }
    }

    if (iType == D2TM_PARTICLE_WORMTRAIL) {
        TIMER_frame--;

        if (TIMER_frame < 0) {
            if (frameIndex <= info.lastAnimFrame)
                TIMER_frame = info.frameDelay;
            else
                TIMER_frame = info.getFadeDelay();

            frameIndex++;

            if (frameIndex > info.lastAnimFrame) {
                frameIndex = info.holdFrame;

                iAlpha -= info.fadeStep;

                if (iAlpha < info.dieAlpha) {
                    die();
                }
            }
        }
    }
    // tank explosion(s)
    if (iType == D2TM_PARTICLE_EXPLOSION_TANK_ONE || iType == D2TM_PARTICLE_EXPLOSION_TANK_TWO ||
            iType == D2TM_PARTICLE_EXPLOSION_STRUCTURE01 || iType == D2TM_PARTICLE_EXPLOSION_STRUCTURE02 ||
            iType == D2TM_PARTICLE_EXPLOSION_GAS) {
        TIMER_frame--;

        if (TIMER_frame < 0) {

            // delay for next frame(s)
            if (frameIndex <= info.lastAnimFrame) {
                TIMER_frame = info.frameDelay;
            }
            else {
                TIMER_frame = info.getFadeDelay();
            }

            frameIndex++;

            if (frameIndex > info.lastAnimFrame) {
                frameIndex = info.holdFrame;

                iAlpha -= info.fadeStep;

                if (iAlpha < info.dieAlpha) {
                    die();
                }
            }
        }
    }

    if (iType == D2TM_PARTICLE_WORMEAT) {
        TIMER_frame--;

        if (TIMER_frame < 0) {
            frameIndex++;

            // delay for next frame(s)
            if (frameIndex <= info.lastAnimFrame) {
                // begins slow, and speeds up after each frame
//                TIMER_frame = (4 - frameIndex) * 32;
                TIMER_frame = info.frameDelay;
            }
            else {
                // frame will stick at its hold frame (eaten)
                frameIndex = info.holdFrame;

                // fade out
                iAlpha -= info.fadeStep;

                // until particle dies
                if (iAlpha < info.dieAlpha) {
                    die();
                }
            }
        }
    }

    // bullets of tanks explode
    if (iType == D2TM_PARTICLE_EXPLOSION_BULLET) {
        TIMER_frame--;
        if (TIMER_frame < 0) {
            TIMER_frame = info.frameDelay;
            frameIndex++;
            if (frameIndex > info.lastAnimFrame) {
                die();
            }

        }

    }

    if (iType == D2TM_PARTICLE_SQUISH01 || iType == D2TM_PARTICLE_SQUISH02 ||
            iType == D2TM_PARTICLE_SQUISH03 || iType == D2TM_PARTICLE_EXPLOSION_ORNI ||
            iType == D2TM_PARTICLE_EXPLOSION_CARRYALL) {
        TIMER_frame--;
        if (TIMER_frame < 0) {
            if (iAlpha > info.dieAlpha) {
                iAlpha -= info.fadeStep;
            }
            else {
                die();
            }

            TIMER_frame = info.frameDelay;
        }
    }

    if (isMuzzleFlash(iType)) {
        TIMER_frame--;
        TIMER_dead--;
        if (TIMER_frame < 0) {
            TIMER_frame = info.frameDelay;
            if (TIMER_dead > 0) {
                if (iAlpha + info.fadeInStep < info.fadeInMaxAlpha)
                    iAlpha += info.fadeInStep;
            }
            else {
                TIMER_dead = -1;
                iAlpha -= info.fadeStep;

                if (iAlpha < info.dieAlpha) {
                    die();
                }
            }
        }
    }


    if (iType == D2TM_PARTICLE_EXPLOSION_FIRE) {
        TIMER_frame--;
        TIMER_dead--;
        if (TIMER_frame < 0) {
            TIMER_frame = info.frameDelay;

            frameIndex++;


            if (frameIndex >= info.frameCount)
                frameIndex = 0;

            if (TIMER_dead < 0) {
                iAlpha -= info.fadeStep;
                if (iAlpha < info.dieAlpha) {
                    die();
                }
            }
            else {
                if (iAlpha + info.fadeInStep < info.fadeInMaxAlpha)
                    iAlpha += info.fadeInStep;
                else
                    iAlpha = info.fadeInMaxAlpha;
            }

        }
    }
}

/**
 * Thoughts 23/12/2021<br/>
 *
 * This should really move to a kind of 'repository' or 'container' thing. Now basically the container is globally
 * scoped. And this factory method finds a new 'free slot' for a particle to be revived. It is a fixed array, no
 * fancy thing. Better would be to have a cParticleContainer/Repository and there add/remove particles. We could
 * query the particles based on viewport coordinates, and do things with them from there (render for instance?).
 * @param x
 * @param y
 * @param iType
 * @param iHouse
 * @param iFrame
 * @return
 */
int cParticle::create(long x, long y, int iType, int iHouse, int iFrame,
                      cGameObjectContext* objects, cInfoContext* info, int iUnitID)
{
    int iNewId = objects->getParticles().findNewSlot();

    if (iNewId < 0) {
        return -1;
    }

    cParticle &pParticle = objects->getParticles()[iNewId];
    const int particleInfoCount = info->getParticleInfos()->size();
    const s_ParticleInfo* spawnInfo = nullptr;
    if (iType >= 0 && iType < particleInfoCount) {
        s_ParticleInfo &sParticle = info->getParticleInfo(iType);
        pParticle.init(sParticle);
        spawnInfo = &sParticle;
    }
    else {
        pParticle.init();
    }

    pParticle.x = x;
    pParticle.y = y;
    pParticle.boundUnitID = iUnitID;

    pParticle.iType = iType;

    // depending on type, set TIMER_dead & FRAME & FRAME TIME
    pParticle.frameIndex = 0;
    pParticle.TIMER_dead = 0;
    pParticle.TIMER_frame = 10;

    pParticle.iHousePal = iHouse;

    pParticle.bAlive = true;
    pParticle.m_hidden = false;

    pParticle.drawXBmpOffset = (pParticle.getFrameWidth() / 2) * -1;
    pParticle.drawYBmpOffset = (pParticle.getFrameHeight() / 2) * -1;
    pParticle.recreateDimensions();

    int firstSpawnedId = -1;
    if (spawnInfo != nullptr) {
        pParticle.TIMER_frame = spawnInfo->spawnFrameTimer;
        if (spawnInfo->spawnFrameTimerRandom > 0) {
            pParticle.TIMER_frame += RNG::rnd(spawnInfo->spawnFrameTimerRandom);
        }
        pParticle.TIMER_dead = spawnInfo->spawnDeadTimer;
        if (spawnInfo->spawnDeadTimerRandom > 0) {
            pParticle.TIMER_dead += RNG::rnd(spawnInfo->spawnDeadTimerRandom);
        }
        if (spawnInfo->startAlphaRandom > 0) {
            pParticle.iAlpha += RNG::rnd(spawnInfo->startAlphaRandom);
        }

        // since x, y is 'center' of particle, we have to compensate for particles that "start" at the bottom
        // (ie, its offset is not in center). So we have to subtract half of the sprite's height
        if (spawnInfo->anchorBottom) {
            pParticle.y += pParticle.drawYBmpOffset;
        }

        // particles that are spawned together with this one
        for (const s_ParticleSpawn &spawn : spawnInfo->spawns) {
            if (spawn.type < 0) continue;
            const int spawnedId = create(x + spawn.offsetX, y + spawn.offsetY, spawn.type,
                                         spawn.inheritHouse ? iHouse : -1, 0, objects, info, iUnitID);
            if (firstSpawnedId < 0) {
                firstSpawnedId = spawnedId;
            }
        }
    }

    if (iType == D2TM_PARTICLE_SMOKE_WITH_SHADOW) {
        pParticle.boundParticleID = firstSpawnedId;
        pParticle.iType = D2TM_PARTICLE_SMOKE; // ugly hack for now, but this reduces the need to duplicate if-statements later
    }

    if (isMuzzleFlash(iType)) {
        pParticle.frameIndex = iFrame;
    }

    pParticle.recolorForHouseIfGiven();
    return iNewId;
}

cParticle& cParticle::getBoundParticle()
{
    return m_services->objects->getParticles()[boundParticleID];
}

void cParticle::init(const s_ParticleInfo &particleInfo)
{
    init();
    if (particleInfo.bmpIndex != TextureID::invalid) {
        bmp = m_gfxdata->getTexture(particleInfo.bmpIndex);
    }

    if (particleInfo.startAlpha > -1 && particleInfo.startAlpha < 256) {
        iAlpha = particleInfo.startAlpha;
    }
    else {
        iAlpha = 255;
    }

    oldParticle = particleInfo.oldParticle;
}

int cParticle::getFrameWidth()
{
    return getParticleInfo().frameWidth;
}

int cParticle::getFrameHeight()
{
    return getParticleInfo().frameHeight;
}

RenderLayerParticle cParticle::getLayer()
{
    return getParticleInfo().layer;
}

void cParticle::recreateDimensions()
{
    dimensions = std::make_unique<cRectangle>(draw_x(), draw_y(), getFrameWidth(), getFrameHeight());
}

void cParticle::think_new()
{
}

void cParticle::bindToUnit(int unitID)
{
    if (boundUnitID > -1) {
        cUnit *pUnit = m_services->objects->getUnit(boundUnitID);
        if (pUnit->isValid()) {
            pUnit->setBoundParticleId(-1);
        }
    }
    boundUnitID = unitID;
}

void cParticle::setPos(float newX, float newY)
{
    addPosX(newX - x);
    addPosY(newY - y);
}

void cParticle::addPosX(float d)
{
    this->x += d;
    if (boundParticleID > -1) {
        cParticle &boundParticle = getBoundParticle();
        if (boundParticle.isValid()) {
            boundParticle.addPosX(d);
        }
        else {
            boundParticleID = -1;
        }
    }
}

void cParticle::addPosY(float d)
{
    this->y += d;
    if (boundParticleID > -1) {
        cParticle &boundParticle = getBoundParticle();
        if (boundParticle.isValid()) {
            boundParticle.addPosY(d);
        }
        else {
            boundParticleID = -1;
        }
    }
}

void cParticle::die()
{
    bindToUnit(-1);
    bAlive = false;
    if (boundParticleID > -1) {
        cParticle &boundParticle = getBoundParticle();
        if (boundParticle.isValid()) {
            boundParticle.die();
        }
    }
    boundParticleID = -1;
}


void cParticle::recolorForHouseIfGiven() {
    if (this->iHousePal < 0) {
        return;
    }

    TextureID bmpIndex = m_services->info->getParticleInfo(iType).bmpIndex;
    if (m_renderer->isSurface8BitPaletted(m_gfxdata->getSurface(toSurfaceID(bmpIndex))) == false) {
        return;
    }
    auto cacheKey = std::make_pair(bmpIndex, iHousePal);

    // Cache test if Texture allready created
    auto it = particleTextureCache.find(cacheKey);
    if (it != particleTextureCache.end()) {
        bmp = it->second;
        return;
    }
    
    cPlayer *player = m_services->objects->getPlayer(this->iHousePal);
    auto tex = m_gfxdata->getSurface(toSurfaceID(bmpIndex));
    auto recoloredBmp = createPlayerTextureFromIndexedSurfaceWithPalette(m_renderer, player, tex, TransparentColorIndex);
    if (recoloredBmp != nullptr) {
        // but why did createTextureFromIndexedSurfaceWithPalette give an error ?
        bmp = recoloredBmp;
        particleTextureCache[cacheKey] = recoloredBmp;
    } else {
        Texture* fallback = m_gfxdata->getTexture(bmpIndex);
        if (fallback != nullptr) {
            bmp = fallback;
        }
    }
}
