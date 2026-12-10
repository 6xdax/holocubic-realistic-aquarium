#include "board.h"
#include "board_config.h"
#include "driver/screen_mirror.h"

#include <FastLED.h>
#include <TFT_eSPI.h>
#include <Wire.h>
#include <utility>

namespace
{
constexpr uint8_t mpu_address = 0x68;
constexpr uint8_t backlight_channel = 0;
TFT_eSPI display(SCREEN_WIDTH, SCREEN_HEIGHT);
lv_disp_draw_buf_t draw_buffer;
lv_disp_drv_t display_driver;
lv_color_t pixels[SCREEN_WIDTH * 80];
CRGB leds[2];
TaskHandle_t status_led_task = nullptr;
bool motion_available = false;
int16_t x_offset = 0;
int16_t y_offset = 0;

void runStatusLed(void *)
{
    // Keep RMT completion waits out of the display and motion loop.
    FastLED.addLeds<WS2812, status_led_pin, GRB>(leds, 2);
    FastLED.setBrightness(72);
    FastLED.clear(true);

    TickType_t wait = portMAX_DELAY;
    for (;;)
    {
        uint32_t color = 0;
        if (xTaskNotifyWait(0, UINT32_MAX, &color, wait) == pdTRUE)
        {
            fill_solid(leds, 2, CRGB(color >> 16, (color >> 8) & 0xff, color & 0xff));
            FastLED.show();
            wait = pdMS_TO_TICKS(160);
        }
        else
        {
            FastLED.clear(true);
            wait = portMAX_DELAY;
        }
    }
}

void flushDisplay(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *colors)
{
    screen_mirror_copy_pixels(area, colors);
    const auto width = lv_area_get_width(area);
    const auto height = lv_area_get_height(area);
    display.startWrite();
    display.setAddrWindow(area->x1, area->y1, width, height);
    display.pushColors(&colors->full, width * height, true);
    display.endWrite();
    lv_disp_flush_ready(driver);
}

bool writeMotionRegister(uint8_t address, uint8_t value)
{
    Wire.beginTransmission(mpu_address);
    Wire.write(address);
    Wire.write(value);
    return Wire.endTransmission() == 0;
}

bool sampleAcceleration(int16_t &x, int16_t &y, int16_t &z)
{
    Wire.beginTransmission(mpu_address);
    Wire.write(static_cast<uint8_t>(0x3b));
    if (Wire.endTransmission(false) != 0 || Wire.requestFrom(mpu_address, uint8_t(6)) != 6)
    {
        return false;
    }

    int16_t *axes[] = {&x, &y, &z};
    for (int16_t *axis : axes)
    {
        const int high = Wire.read();
        const int low = Wire.read();
        *axis = static_cast<int16_t>(high << 8 | low);
    }
    return true;
}
}

void beginDisplay()
{
    ledcSetup(backlight_channel, 5000, 8);
    ledcAttachPin(backlight_pin, backlight_channel);
    ledcWrite(backlight_channel, 255);

    lv_init();
    display.begin();
    // These two MADCTL modes match HoloCubic AIO's prism mirror options.
    static_assert(panel_rotation >= 0 && panel_rotation <= 5, "Choose a panel rotation from 0 through 5");
    const int rotation = panel_rotation == 4 ? 0 : panel_rotation == 5 ? 3 : panel_rotation;
    display.setRotation(rotation);
    if (panel_rotation >= 4)
    {
        display.writecommand(TFT_MADCTL);
        display.writedata(TFT_MAD_MX | TFT_MAD_COLOR_ORDER |
                          (panel_rotation == 5 ? TFT_MAD_MY | TFT_MAD_MV : 0));
    }
    display.fillScreen(TFT_BLACK);
    display.writecommand(ST7789_DISPON);

    lv_disp_draw_buf_init(&draw_buffer, pixels, nullptr, sizeof(pixels) / sizeof(pixels[0]));
    lv_disp_drv_init(&display_driver);
    display_driver.hor_res = SCREEN_WIDTH;
    display_driver.ver_res = SCREEN_HEIGHT;
    display_driver.flush_cb = flushDisplay;
    display_driver.draw_buf = &draw_buffer;
    lv_disp_drv_register(&display_driver);
    ledcWrite(backlight_channel, 255 * (100 - backlight_percent) / 100);
}

void beginMotion()
{
    Wire.begin(imu_sda_pin, imu_scl_pin);
    Wire.setClock(400000);
    if (!writeMotionRegister(0x6b, 0x01) || !writeMotionRegister(0x1c, 0x00) ||
        !writeMotionRegister(0x1a, 0x03))
    {
        Serial.println("MPU6050 not detected. The aquarium will continue without gestures.");
        return;
    }

    Serial.println("Keep HoloCubic upright while calibrating the accelerometer.");
    delay(200);
    int32_t sum_x = 0;
    int32_t sum_y = 0;
    constexpr int samples = 64;
    for (int i = 0; i < samples; ++i)
    {
        int16_t x, y, z;
        if (!sampleAcceleration(x, y, z))
        {
            Serial.println("MPU6050 calibration did not complete.");
            return;
        }
        sum_x += x;
        sum_y += y;
        delay(10);
    }
    x_offset = sum_x / samples;
    y_offset = sum_y / samples;
    motion_available = true;
}

ImuAction readMotion()
{
    ImuAction action{UNKNOWN, 0, 0, 0, false};
    if (!motion_available || !sampleAcceleration(action.v_ax, action.v_ay, action.v_az))
    {
        return action;
    }
    action.valid = true;
    action.v_ax = constrain(static_cast<int>(action.v_ax) - x_offset, -32767, 32767);
    action.v_ay = constrain(static_cast<int>(action.v_ay) - y_offset, -32767, 32767);
    if (imu_orientation & 1) action.v_ax = -action.v_ax;
    if (imu_orientation & 2) action.v_ay = -action.v_ay;
    if (imu_orientation & 4) action.v_az = -action.v_az;
    if (imu_orientation & 8) std::swap(action.v_ax, action.v_ay);

    const int pitch = abs(action.v_ax);
    const int roll = abs(action.v_ay);
    constexpr int tilt_threshold = 4000;
    if (pitch > tilt_threshold && pitch >= roll)
    {
        action.active = action.v_ax > 0 ? UP : RETURN;
    }
    else if (roll > tilt_threshold)
    {
        action.active = action.v_ay > 0 ? TURN_LEFT : TURN_RIGHT;
    }
    return action;
}

void beginStatusLed()
{
    xTaskCreatePinnedToCore(runStatusLed, "status_led", 2048, nullptr, tskIDLE_PRIORITY + 1,
                            &status_led_task, xPortGetCoreID());
}

void rgb_flash(uint8_t red, uint8_t green, uint8_t blue)
{
    if (status_led_task != nullptr)
    {
        const uint32_t color = (uint32_t(red) << 16) | (uint32_t(green) << 8) | blue;
        xTaskNotify(status_led_task, color, eSetValueWithOverwrite);
    }
}
