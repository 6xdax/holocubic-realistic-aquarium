#pragma once

#include <Arduino.h>

constexpr int SCREEN_WIDTH = 240;
constexpr int SCREEN_HEIGHT = 240;

enum ACTIVE_TYPE { UNKNOWN, TURN_LEFT, TURN_RIGHT, UP, RETURN };

struct ImuAction
{
    ACTIVE_TYPE active;
    int16_t v_ax, v_ay, v_az;
    bool valid;
};

void beginDisplay();
void beginMotion();
void beginStatusLed();
void serviceStatusLed(uint32_t now);
void rgb_flash(uint8_t red, uint8_t green, uint8_t blue);
ImuAction readMotion();
