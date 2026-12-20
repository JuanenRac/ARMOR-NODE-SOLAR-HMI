// ARMOR-NODE-SOLAR-HMI - the sound of the board: the codec ES8311 with the amplifier NS4150 and its one microphone, on one I2S port (core/audio_plan.hpp says what is played).
// Nothing of it is set up until the first sound or the first look at the microphone. The microphone is only read while its test is on the screen: nothing is kept or sent.
// NOT VERIFIED ON A BOARD.
// Copyright (C) 2026 JuanenRac (Electro Hobby 3D) <electrohobby3d@gmail.com>. GPL-3.0-or-later.
#pragma once
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

#include "audio_plan.hpp"
#include "panel_config.hpp"

namespace armor::solarhmi::audio {

// Asks for the sound of an event, played by a task of its own: the recorded message of the card when spoken messages are on and there is one for the language, else the beeps. Nothing
// while the sound is off or the volume is zero.
void play(sound::Event event, const PanelConfig& config);

// Reads the microphone for some seconds more (the test on the screen asks again while it is shown) and gives the last level, 0 to 100; -1 while there is none (the codec does not answer).
int microphone_level();

// Records the microphone (16 kHz, one channel) until `record_stop` or for `max_seconds` at most, and gives the samples to `done` on the sound task; empty when the codec does not
// answer. False while one is already being recorded. Only a touch of a person starts it (the spoken order button).
bool record_start(int max_seconds, std::function<void(std::vector<std::int16_t>)> done);
void record_stop();
bool recording();
// Cuts what is playing and drops what waits to be played.
void hush();

}  // namespace armor::solarhmi::audio
