#include "aquarium/aquarium.h"
#include "board.h"
#include "driver/screen_mirror.h"
#include "driver/usb_theme_upload.h"

#include <WiFi.h>

#if __has_include("wifi_credentials.h")
#include "wifi_credentials.h"
#endif

void setup()
{
    Serial.begin(115200);
    Serial.println("HoloCubic Realistic Aquarium");
    beginStatusLed();
    beginDisplay();
    beginMotion();
    Serial.println(loadTfAquariumTheme() ? "TF aquarium textures loaded." : "Using built-in aquarium textures.");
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
    delay(5);
}
