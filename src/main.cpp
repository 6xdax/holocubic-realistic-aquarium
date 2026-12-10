#include "aquarium/aquarium.h"
#include "board.h"
#include "board_config.h"
#include "driver/screen_mirror.h"

#include <SD.h>
#include <SPI.h>
#include <WiFi.h>

#if __has_include("wifi_credentials.h")
#include "wifi_credentials.h"
#endif

namespace
{
bool loadTfAssets()
{
    static SPIClass tf_spi(HSPI);
    constexpr uint32_t tf_frequency = 20000000;
    tf_spi.begin(tf_sck_pin, tf_miso_pin, tf_mosi_pin, tf_cs_pin);
    const bool mounted = SD.begin(tf_cs_pin, tf_spi, tf_frequency);
    const bool loaded = mounted && loadAquariumTheme(SD);
    if (mounted)
    {
        SD.end();
    }
    tf_spi.end();
    return loaded;
}
}

void setup()
{
    Serial.begin(115200);
    Serial.println("HoloCubic Realistic Aquarium");
    beginStatusLed();
    beginDisplay();
    beginMotion();
    Serial.println(loadTfAssets() ? "TF aquarium textures loaded." : "Using built-in aquarium textures.");
    beginAquarium();

#if defined(AQUARIUM_WIFI_SSID) && defined(AQUARIUM_WIFI_PASSWORD)
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(AQUARIUM_WIFI_SSID, AQUARIUM_WIFI_PASSWORD);
#endif
}

void loop()
{
    screen_mirror_poll_usb();
#if defined(AQUARIUM_WIFI_SSID) && defined(AQUARIUM_WIFI_PASSWORD)
    if (WiFi.status() == WL_CONNECTED)
    {
        screen_mirror_start();
    }
#endif
    updateAquarium();
    lv_timer_handler();
    screen_mirror_capture_if_requested();
    serviceStatusLed(millis());
    delay(5);
}
