#pragma once

// 4 is the standard HoloCubic prism orientation. Use 0 for an unmirrored panel.
constexpr int panel_rotation = 4;
// Bit mask: 1 reverses X, 2 reverses Y, 4 reverses Z, 8 swaps X and Y.
constexpr int imu_orientation = 0;
constexpr int backlight_percent = 65;

constexpr int backlight_pin = 5;
constexpr int imu_sda_pin = 32;
constexpr int imu_scl_pin = 33;
constexpr int status_led_pin = 27;

constexpr int tf_sck_pin = 14;
constexpr int tf_miso_pin = 26;
constexpr int tf_mosi_pin = 13;
constexpr int tf_cs_pin = 15;
