/**
 * @file AbstractMentat.cpp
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

#include "AbstractMentat.h"
#include "gameobjects/players/HouseID.hpp"
#include "definitions.h"
#include "include/eGameState.h"
#include "drawers/SDLDrawer.hpp"
#include "utils/RNG.hpp"
#include "context/GameContext.hpp"
#include "game/GameStateTransition.hpp"
#include "game/MentatFlow.hpp"
#include "game/cGameSettings.h"
#include "gui/GuiButton.h"
#include "utils/Graphics.hpp"
// #include "utils/common.h"
#include "utils/Log.h"
#include "drawers/cTextDrawer.h"

#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <format>
#include "include/cAssert.h"
#include "context/GraphicsContext.hpp"
#include "context/TextContext.hpp"
#include "include/Texture.hpp"
#include "utils/cRectangle.h"
#include "controls/sMouseEvent.h"

// The mentat screen artwork was designed for 640x480. On higher resolutions it
// is centered, so the offset is half the extra pixels on each axis.
static constexpr int MENTAT_SCREEN_W = 640;
static constexpr int MENTAT_SCREEN_H = 480;

AbstractMentat::AbstractMentat(GameContext* ctx, cGameSettings* settings, GameStateTransition* stateTransitions, MentatFlow* mentatFlow, bool canMissionSelect)
{
    d2tm_assert(ctx != nullptr);
    d2tm_assert(settings != nullptr);
    m_stateTransitions = stateTransitions;
    d2tm_assert(m_stateTransitions != nullptr);
    m_mentatFlow = mentatFlow;
    gfxmentat = ctx->getGraphicsContext()->gfxmentat.get();
    m_textDrawer = ctx->getTextContext()->getBeneTextDrawer();
    m_sdlDrawer = ctx->getSDLDrawer();
    iMentatSentence = -1;

    TIMER_Speaking = -1;
    TIMER_Mouth = 0;
    TIMER_Eyes = 0;
    TIMER_Other = 0;
    TIMER_movie = 0;

    iMentatMouth = 3;
    iMentatEyes = 3;
    iMovieFrame = -1;

    house = houseID::GENERALHOUSE;

    gfxmovie = nullptr;
    leftButton = nullptr;
    rightButton = nullptr;
    // the mentat does not *own* the bitmaps
    leftButtonBmp = nullptr;
    rightButtonBmp = nullptr;
    leftGuiButton = nullptr;
    rightGuiButton = nullptr;

    if (canMissionSelect) {

        int length = m_textDrawer->getTextLength("Mission select");
        const cRectangle &toMissionSelectRect = m_textDrawer->getAsRectangle(settings->getScreenW() - length,
                                                settings->getScreenH() - m_textDrawer->getFontHeight(),
                                                "Mission select");

        auto gui_btn_toMissionSelect = GuiButtonBuilder()
            .withRect(toMissionSelectRect)
            .withLabel("Mission select")
            .withTextDrawer(m_textDrawer)
            .withRenderer(m_sdlDrawer)
            .withTheme(cGuiThemeBuilder().light().build())
            .withKind(GuiRenderKind::TRANSPARENT_WITHOUT_BORDER)
            .onClick([this] {
                m_stateTransitions->setNextState(eGameState::MISSIONSELECT);
            })
            .build();
        m_guiBtnToMissionSelect = std::move(gui_btn_toMissionSelect);
    }
    else {
        m_guiBtnToMissionSelect = nullptr;
    }

    state = INIT;

    offsetX = (settings->getScreenW() - MENTAT_SCREEN_W) / 2;
    offsetY = (settings->getScreenH() - MENTAT_SCREEN_H) / 2;
    movieTopleftX = offsetX + 256;
    movieTopleftY = offsetY + 120;
    Logger::info(COMP_GAME, "AbstractMentat::AbstractMentat", "Initialized AbstractMentat with mission select button: {}", canMissionSelect);
}

AbstractMentat::~AbstractMentat()
{
    leftButtonBmp = nullptr;
    rightButtonBmp = nullptr;
    // m_guiBtnToMissionSelect will be a unique_ptr, auto-cleaned
    Logger::info(COMP_GAME, "AbstractMentat::~AbstractMentat", "Destroying AbstractMentat");
}

void AbstractMentat::think()
{
    if (state == INIT) {
        // no thinking for init state
        return;
    }

    if (state == SPEAKING) {
        if (TIMER_Speaking > 0) {
            TIMER_Speaking--;
        }
        else if (TIMER_Speaking == 0) {
            // calculate speaking stuff
            iMentatSentence += 2; // makes 0, 2, etc.

            // done talking
            if (iMentatSentence > 8) {
                state = AWAITING_RESPONSE;
                return;
            }

            // lentgh calculation of time
            int iLength = static_cast<int>(sentence[iMentatSentence].size());
            iLength += static_cast<int>(sentence[iMentatSentence + 1].size());

            // nothing to say, await response
            if (iLength < 2) {
                state = AWAITING_RESPONSE;
                return;
            }

            TIMER_Speaking = iLength * 12;
        }

        thinkMouth();
    }
    else {
        iMentatMouth = 0; // keep lips sealed
    }

    // eyes blink always
    thinkEyes();

    // regardless, think about movie animation
    thinkMovie();
}

void AbstractMentat::thinkMovie()
{
    if (gfxmovie != nullptr) {
        TIMER_movie++;

        if (TIMER_movie > 20) {
            iMovieFrame++;

            if (iMovieFrame == gfxmovie->getNumberOfFiles()) {
                iMovieFrame = 0;
            }
            TIMER_movie = 0;
        }
    }
}

void AbstractMentat::thinkEyes()
{
    if (TIMER_Eyes > 0) {
        TIMER_Eyes--;
    }
    else {
        int i = RNG::rnd(100);

        int iWas = iMentatEyes;

        if (i < 30) {
            iMentatEyes = 3;
        }
        else if (i < 60) {
            iMentatEyes = 0;
        }
        else {
            iMentatEyes = 4;
        }

        // its the same
        if (iMentatEyes == iWas) {
            iMentatEyes = RNG::rnd(4);
        }

        if (iMentatEyes != 4) {
            TIMER_Eyes = 90 + RNG::rnd(160);
        }
        else {
            TIMER_Eyes = 30;
        }
    }
}

void AbstractMentat::thinkMouth()  // MOUTH
{
    if (TIMER_Mouth > 0) {
        TIMER_Mouth--;
    }
    else {
        // still speaking
        if (TIMER_Speaking > 0) {

            int iOld = iMentatMouth;

            if (iMentatMouth == 0) { // mouth is shut
                // when mouth is shut, we wait a bit.
                if (RNG::rnd(100) < 45) {
                    iMentatMouth += (1 + RNG::rnd(4));
                }
                else {
                    TIMER_Mouth = 25; // wait
                }
            }
            else {
                iMentatMouth += (1 + RNG::rnd(4));
            }

            // correct any frame
            if (iMentatMouth > 4) {
                iMentatMouth -= 5;
            }

            // Test if we did not set the timer, when not, we changed stuff, and we
            // have to make sure we do not reshow the same animation.. which looks
            // odd!
            if (TIMER_Mouth <= 0) {
                // did not change mouth, force it
                if (iMentatMouth == iOld) {
                    iMentatMouth++;
                }

                // correct if needed:
                if (iMentatMouth > 4) {
                    iMentatMouth -= 5;
                }
            }
        }
        else {
            iMentatMouth = 0; // when there is no sentence, do not animate mouth
        }

        if (TIMER_Mouth <= 0) {
            TIMER_Mouth = 13 + RNG::rnd(15);
        }
    } // Animating mouth

}

void AbstractMentat::draw()
{
    m_sdlDrawer->renderClearToColor(Color{7,7,15,255});
    m_sdlDrawer->renderRectColor(offsetX-1, offsetY-1, 641, 481, Color{64, 64,89,255});
    m_sdlDrawer->renderRectColor(offsetX-2, offsetY-2, 642, 482, Color{40,40,60,255});
    m_sdlDrawer->renderRectColor(offsetX-3, offsetY-3, 643, 483, Color{0,0,0,255});

    // movie
    draw_movie();

    Texture *tmp = getBackgroundBitmap();
    cRectangle dest = {offsetX, offsetY, MENTAT_SCREEN_W, MENTAT_SCREEN_H};
    m_sdlDrawer->renderStrechFullSprite(tmp, dest);

    draw_eyes();
    draw_mouth();
    draw_other();

    if (state == SPEAKING) {
        // draw text that is being spoken
        if (iMentatSentence >= 0) {
            m_textDrawer->drawText(offsetX + 17, offsetY + 17,Color{0, 0, 0,255},sentence[iMentatSentence]);
            m_textDrawer->drawText(offsetX + 17, offsetY + 17,Color{255, 255, 255,255},sentence[iMentatSentence]);

            m_textDrawer->drawText(offsetX + 17, offsetY + 37,Color{0, 0, 0,255},sentence[iMentatSentence+1]);
            m_textDrawer->drawText(offsetX + 17, offsetY + 36,Color{255, 255, 255,255},sentence[iMentatSentence+1]);
        }
    }

    if (state == AWAITING_RESPONSE) {
        if (leftGuiButton) {
            leftGuiButton->draw();
        }
        if (rightGuiButton){
            rightGuiButton->draw();
        }
    }

    if (m_guiBtnToMissionSelect) {
        m_guiBtnToMissionSelect->draw();
    }
}

Texture *AbstractMentat::getBackgroundBitmap() const
{
    if (m_backgroundTexture == TextureID::invalid) return nullptr;
    return gfxmentat->getTexture(m_backgroundTexture);
}

void AbstractMentat::draw_movie()
{
    if (gfxmovie == nullptr) return;
    if (iMovieFrame < 0) return;

    // drawing only, circulating is done in think function
    Texture *tmp = gfxmovie->getFrameTexture(iMovieFrame);
    if (tmp == nullptr) return;
    cRectangle dest = {movieTopleftX, movieTopleftY,tmp->w, tmp->h};
    m_sdlDrawer->renderStrechFullSprite(tmp, dest);
}

void AbstractMentat::initSentences()
{
    for (auto &line : sentence) {
        line.clear();
    }
}

void AbstractMentat::setSentence(int i, const std::string &text)
{
    sentence[i] = text.substr(0, 254); // the old char buffer held at most 254 characters
    Logger::info(COMP_GAME, "AbstractMentat::setSentence", "Sentence[{}]={}", i, text);
}

void AbstractMentat::loadScene(const std::string &scene)
{
    // Quarter-Master was here.
    gfxmovie = nullptr;

    const std::string filename = "data/scenes/sdl_" + scene + ".dat";

    gfxmovie = std::make_shared<Graphics>(m_sdlDrawer->getRenderer(),filename);

    TIMER_movie = 0;
    iMovieFrame=0;

    // a pack that could not be opened holds no files
    if (gfxmovie->getNumberOfFiles() > 0) {
        Logger::info(COMP_GAME, "AbstractMentat", "Successful loaded scene [{}]", filename);
        return;
    }

    gfxmovie=nullptr;
    Logger::error(COMP_GAME, "AbstractMentat", "Failed to load scene [{}]", filename);
}

void AbstractMentat::speak()
{
    TIMER_Speaking = 0;
    TIMER_Mouth = 0;
    iMentatSentence = -2; // ugh
    state = SPEAKING;
}

void AbstractMentat::resolveFaceFrames(const std::array<std::string_view, 5> &eyes, const std::array<std::string_view, 5> &mouth)
{
    for (std::size_t i = 0; i < eyes.size(); i++) {
        m_eyesTextures[i] = gfxmentat->getTextureID(eyes[i]);
        m_mouthTextures[i] = gfxmentat->getTextureID(mouth[i]);
    }
}

void AbstractMentat::buildLeftButton(Texture *bmp, int x, int y)
{
    leftButton = std::make_unique<cRectangle>(offsetX + x, offsetY + y, bmp->w, bmp->h);
    leftButtonBmp = bmp;
}

void AbstractMentat::buildRightButton(Texture *bmp, int x, int y)
{
    rightButton = std::make_unique<cRectangle>(offsetX + x, offsetY + y, bmp->w, bmp->h);
    rightButtonBmp = bmp;
}

void AbstractMentat::resetSpeak()
{
    speak();
}

void AbstractMentat::onNotifyMouseEvent(const s_MouseEvent &event)
{
    // Always keep button hover state current so focus is correct when buttons re-appear
    if (event.eventType == MOUSE_MOVED_TO) {
        if (m_guiBtnToMissionSelect) {
            m_guiBtnToMissionSelect->onNotifyMouseEvent(event);
        }
        if (leftGuiButton) {
            leftGuiButton->onNotifyMouseEvent(event);
        }
        if (rightGuiButton) {
            rightGuiButton->onNotifyMouseEvent(event);
        }
        return;
    }

    if (state == SPEAKING) {
        if (m_guiBtnToMissionSelect) {
            m_guiBtnToMissionSelect->onNotifyMouseEvent(event);
        }
        if (event.eventType == MOUSE_LEFT_BUTTON_CLICKED) {
            if (TIMER_Speaking > 0) {
                TIMER_Speaking = 1;
            }
        }
    }

    if (state == AWAITING_RESPONSE) {
        if (m_guiBtnToMissionSelect) {
            m_guiBtnToMissionSelect->onNotifyMouseEvent(event);
        }
        if (leftGuiButton) {
            leftGuiButton->onNotifyMouseEvent(event);
        }
        if (rightGuiButton) {
            rightGuiButton->onNotifyMouseEvent(event);
        }
    }
}

void AbstractMentat::onNotifyKeyboardEvent(const cKeyboardEvent &event)
{
    if (m_guiBtnToMissionSelect) {
        m_guiBtnToMissionSelect->onNotifyKeyboardEvent(event);
    }
}