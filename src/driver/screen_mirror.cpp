#include "screen_mirror.h"
#include "screen_mirror_page.h"
#include "usb_mirror_codec.h"
#include "usb_theme_upload.h"
#include "board.h"
#include <WiFi.h>
#include <ESPmDNS.h>

#include <esp_http_server.h>
#include <lwip/sockets.h>
#include <cstring>
#include <cstdlib>
#include <memory>

namespace
{
constexpr uint16_t mirror_port = 8082;
constexpr int full_size = 240;
constexpr int reduced_size = 120;
constexpr unsigned long monitor_baud = 115200;
constexpr unsigned long mirror_baud = 921600;
constexpr size_t usb_packet_capacity = 16 * 1024;
static_assert(SCREEN_WIDTH == full_size && SCREEN_HEIGHT == full_size,
              "The mirror page expects a 240 x 240 display");
static_assert(LV_COLOR_DEPTH == 16, "The mirror expects RGB565 LVGL pixels");
static_assert(!LV_COLOR_16_SWAP && sizeof(lv_color_t) == 2, "USB expects native RGB565");

struct UsbDelta
{
    uint8_t *payload;
    uint32_t *row_hashes;
    size_t length;
    size_t first_row;
    size_t next_row;
};

struct Capture
{
    uint8_t *pixels;
    int side;
    unsigned source_pixels;
    bool ready;
    UsbDelta *delta;
};

struct Frame
{
    std::unique_ptr<uint8_t, decltype(&std::free)> pixels{nullptr, &std::free};
    int side;
};

enum class FrameStatus
{
    Ready,
    Idle,
    Busy
};

lv_obj_t *aquarium_screen = nullptr;
SemaphoreHandle_t capture_mutex = nullptr;
SemaphoreHandle_t capture_done = nullptr;
SemaphoreHandle_t request_mutex = nullptr;
Capture *pending_capture = nullptr;
Capture *rendering_capture = nullptr;
bool screen_available = false;
httpd_handle_t mirror_server = nullptr;
TaskHandle_t usb_task = nullptr;

void forget_screen(lv_event_t *event)
{
    lv_obj_t *screen = lv_event_get_target(event);
    if (aquarium_screen == screen)
    {
        aquarium_screen = nullptr;
    }
}

esp_err_t frame_status(httpd_req_t *request, const char *status)
{
    httpd_resp_set_status(request, status);
    return httpd_resp_send(request, "", 0);
}

bool on_station_network(httpd_req_t *request)
{
    sockaddr_in local = {};
    socklen_t length = sizeof(local);
    return WiFi.status() == WL_CONNECTED &&
           getsockname(httpd_req_to_sockfd(request), reinterpret_cast<sockaddr *>(&local), &length) == 0 &&
           local.sin_family == AF_INET && local.sin_addr.s_addr == uint32_t(WiFi.localIP());
}

esp_err_t serve_page(httpd_req_t *request)
{
    if (!on_station_network(request))
    {
        return frame_status(request, "403 Forbidden");
    }
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_send(request, screen_mirror_page, sizeof(screen_mirror_page) - 1);
}

bool init_capture()
{
    if (capture_mutex == nullptr)
    {
        capture_mutex = xSemaphoreCreateMutex();
    }
    if (capture_done == nullptr)
    {
        capture_done = xSemaphoreCreateBinary();
    }
    if (request_mutex == nullptr)
    {
        request_mutex = xSemaphoreCreateMutex();
    }
    return capture_mutex != nullptr && capture_done != nullptr && request_mutex != nullptr;
}

FrameStatus capture_frame(Frame &frame, int side, UsbDelta *delta = nullptr)
{
    if (xSemaphoreTake(request_mutex, pdMS_TO_TICKS(100)) != pdTRUE)
    {
        return FrameStatus::Busy;
    }
    xSemaphoreTake(capture_mutex, portMAX_DELAY);
    const bool available = screen_available;
    xSemaphoreGive(capture_mutex);
    if (!available)
    {
        xSemaphoreGive(request_mutex);
        return FrameStatus::Idle;
    }

    if (delta == nullptr)
    {
        frame.pixels.reset(static_cast<uint8_t *>(std::malloc(side * side)));
        if (!frame.pixels && side == full_size)
        {
            side = reduced_size;
            frame.pixels.reset(static_cast<uint8_t *>(std::malloc(side * side)));
        }
        if (!frame.pixels)
        {
            xSemaphoreGive(request_mutex);
            return FrameStatus::Busy;
        }
    }

    frame.side = side;
    Capture capture = {frame.pixels.get(), side, 0, false, delta};
    xSemaphoreTake(capture_done, 0);
    xSemaphoreTake(capture_mutex, portMAX_DELAY);
    pending_capture = &capture;
    xSemaphoreGive(capture_mutex);

    xSemaphoreTake(capture_done, pdMS_TO_TICKS(900));
    // Synchronize with the display task before releasing the request's buffer.
    xSemaphoreTake(capture_mutex, portMAX_DELAY);
    pending_capture = nullptr;
    xSemaphoreGive(capture_mutex);
    xSemaphoreGive(request_mutex);
    return capture.ready ? FrameStatus::Ready : FrameStatus::Idle;
}

esp_err_t serve_frame(httpd_req_t *request)
{
    if (!on_station_network(request))
    {
        return frame_status(request, "403 Forbidden");
    }
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");

    Frame frame;
    const FrameStatus status = capture_frame(frame, full_size);
    if (status == FrameStatus::Idle)
    {
        return frame_status(request, "204 No Content");
    }
    if (status == FrameStatus::Busy)
    {
        return frame_status(request, "503 Service Unavailable");
    }

    httpd_resp_set_type(request, "application/octet-stream");
    return httpd_resp_send(request, reinterpret_cast<const char *>(frame.pixels.get()), frame.side * frame.side);
}

void copy_usb_rows(UsbDelta &delta, int top, int bottom, const lv_color_t *colors)
{
    for (int y = top; y <= bottom; ++y, colors += usb_mirror::width)
    {
        if (size_t(y) < delta.first_row || delta.next_row != 0)
        {
            continue;
        }
        const uint32_t hash = usb_mirror::checksum(reinterpret_cast<const uint8_t *>(colors), usb_mirror::row_bytes);
        if (hash == delta.row_hashes[y])
        {
            continue;
        }

        uint16_t pixels[usb_mirror::width];
        std::memcpy(pixels, colors, sizeof(pixels));
        uint8_t encoded[usb_mirror::row_bytes];
        const size_t length = usb_mirror::encode_row(pixels, encoded);
        constexpr size_t row_header = 3;
        if (usb_mirror::header_bytes + delta.length + row_header + length > usb_packet_capacity)
        {
            delta.next_row = y;
            break;
        }

        uint8_t *destination = delta.payload + delta.length;
        destination[0] = y;
        usb_mirror::write16(destination + 1, length);
        std::memcpy(destination + row_header, encoded, length);
        delta.length += row_header + length;
        delta.row_hashes[y] = hash;
    }
}

void send_usb_packet(uint8_t *packet, uint8_t flags, uint16_t sequence, size_t length)
{
    std::memcpy(packet, usb_mirror::magic, sizeof(usb_mirror::magic));
    packet[4] = flags;
    usb_mirror::write16(packet + 5, sequence);
    usb_mirror::write16(packet + 7, length);
    const uint32_t hash = usb_mirror::checksum(packet + usb_mirror::header_bytes, length);
    usb_mirror::write16(packet + 9, hash & 0xffff);
    usb_mirror::write16(packet + 11, hash >> 16);
    Serial.write(packet, usb_mirror::header_bytes + length);
}

constexpr uint32_t usb_command_bit(uint8_t command)
{
    return 1u << (command - usb_mirror::start_command);
}

void usb_task_handler(void *)
{
    bool active = false;
    bool need_key = true;
    size_t first_row = 0;
    uint16_t sequence = 0;
    uint32_t row_hashes[usb_mirror::height];
    std::unique_ptr<uint8_t, decltype(&std::free)> packet(nullptr, &std::free);
    for (;;)
    {
        uint32_t commands = 0;
        const bool notified = xTaskNotifyWait(0, UINT32_MAX, &commands,
                                              active ? pdMS_TO_TICKS(6000) : portMAX_DELAY) == pdTRUE;
        if (!notified || (commands & usb_command_bit(usb_mirror::stop_command)))
        {
            if (active)
            {
                Serial.flush();
                Serial.updateBaudRate(monitor_baud);
                packet.reset();
                active = false;
            }
            continue;
        }
        if (commands & usb_command_bit(usb_mirror::start_command))
        {
            Serial.print("\n!HCUSB3 READY\n");
            Serial.flush();
            if (!active)
            {
                Serial.updateBaudRate(mirror_baud);
                active = true;
            }
            sequence = 0;
            need_key = true;
        }
        if (!active || !(commands & (usb_command_bit(usb_mirror::key_command) |
                                     usb_command_bit(usb_mirror::next_command))))
        {
            continue;
        }

        if (!packet)
        {
            packet.reset(static_cast<uint8_t *>(std::malloc(usb_packet_capacity)));
        }
        if (!packet)
        {
            uint8_t busy[usb_mirror::header_bytes];
            send_usb_packet(busy, 1, sequence, 0);
            continue;
        }

        const bool key = need_key || (commands & usb_command_bit(usb_mirror::key_command));
        if (key)
        {
            first_row = 0;
            const uint8_t black_row[usb_mirror::row_bytes] = {};
            const uint32_t black_hash = usb_mirror::checksum(black_row, sizeof(black_row));
            for (uint32_t &hash : row_hashes)
            {
                hash = black_hash;
            }
        }

        UsbDelta delta = {packet.get() + usb_mirror::header_bytes, row_hashes, 0, first_row, 0};
        Frame frame;
        const FrameStatus status = capture_frame(frame, full_size, &delta);
        if (status == FrameStatus::Ready)
        {
            uint8_t flags = key ? 3 : 2;
            if (delta.next_row != 0)
            {
                flags |= 0x80;
            }
            first_row = delta.next_row;
            send_usb_packet(packet.get(), flags, sequence++, delta.length);
            need_key = false;
        }
        else
        {
            send_usb_packet(packet.get(), status == FrameStatus::Idle ? 0 : 1, sequence, 0);
            need_key = true;
        }
    }
}
}

void screen_mirror_set_aquarium(lv_obj_t *screen)
{
    aquarium_screen = screen;
    lv_obj_add_event_cb(screen, forget_screen, LV_EVENT_DELETE, nullptr);
}

bool screen_mirror_screen_is_supported()
{
    lv_obj_t *active = lv_scr_act();
    return active != nullptr && active == aquarium_screen;
}

void screen_mirror_start()
{
    static IPAddress announced_ip;
    if (mirror_server == nullptr)
    {
        static TickType_t last_attempt;
        static bool attempted = false;
        const TickType_t now = xTaskGetTickCount();
        if (attempted && now - last_attempt < pdMS_TO_TICKS(3000))
        {
            return;
        }
        attempted = true;
        last_attempt = now;

        if (!init_capture())
        {
            return;
        }

        httpd_config_t config = HTTPD_DEFAULT_CONFIG();
        config.server_port = mirror_port;
        config.max_open_sockets = 3;
        config.max_uri_handlers = 2;
        config.lru_purge_enable = true;
        config.recv_wait_timeout = 2;
        config.send_wait_timeout = 1;
        if (httpd_start(&mirror_server, &config) != ESP_OK)
        {
            return;
        }

        const httpd_uri_t page_route = {"/", HTTP_GET, serve_page, nullptr};
        const httpd_uri_t frame_route = {"/frame", HTTP_GET, serve_frame, nullptr};
        if (httpd_register_uri_handler(mirror_server, &page_route) != ESP_OK ||
            httpd_register_uri_handler(mirror_server, &frame_route) != ESP_OK)
        {
            httpd_stop(mirror_server);
            mirror_server = nullptr;
            return;
        }
        MDNS.begin("realistic-aquarium");
    }

    const IPAddress ip = WiFi.localIP();
    if (announced_ip != ip)
    {
        announced_ip = ip;
        Serial.printf("Screen mirror: http://%s:%u/\n", ip.toString().c_str(), unsigned(mirror_port));
    }
}

void screen_mirror_poll_usb()
{
    usbThemeCheckTimeout();
    uint32_t commands = 0;
    const int waiting = Serial.available();
    for (int i = 0; i < waiting; ++i)
    {
        const int byte = Serial.read();
        if (byte < 0 || usbThemeConsume(static_cast<uint8_t>(byte)))
        {
            continue;
        }
        if (byte >= usb_mirror::start_command && byte <= usb_mirror::stop_command)
        {
            commands |= usb_command_bit(byte);
        }
    }
    if (commands == 0 || usbThemeReceiving() || !init_capture())
    {
        return;
    }
    if (usb_task == nullptr)
    {
        if (!(commands & usb_command_bit(usb_mirror::start_command)) ||
            xTaskCreatePinnedToCore(usb_task_handler, "usb_mirror", 4096, nullptr,
                                    tskIDLE_PRIORITY + 1, &usb_task, 0) != pdPASS)
        {
            return;
        }
    }
    xTaskNotify(usb_task, commands, eSetBits);
}

void screen_mirror_capture_if_requested()
{
    if (capture_mutex == nullptr || capture_done == nullptr ||
        xSemaphoreTake(capture_mutex, 0) != pdTRUE)
    {
        return;
    }

    screen_available = screen_mirror_screen_is_supported();
    if (pending_capture != nullptr)
    {
        if (screen_available)
        {
            rendering_capture = pending_capture;
            // LVGL usually flushes only changed regions. A full refresh makes
            // each browser frame complete without storing a second framebuffer.
            lv_obj_invalidate(lv_scr_act());
            lv_refr_now(lv_disp_get_default());
            rendering_capture->ready = rendering_capture->source_pixels == SCREEN_WIDTH * SCREEN_HEIGHT;
            rendering_capture = nullptr;
        }
        pending_capture = nullptr;
        xSemaphoreGive(capture_done);
    }
    xSemaphoreGive(capture_mutex);
}

void screen_mirror_copy_pixels(const lv_area_t *area, const lv_color_t *colors)
{
    if (rendering_capture == nullptr || area->x1 < 0 || area->y1 < 0 ||
        area->x2 >= SCREEN_WIDTH || area->y2 >= SCREEN_HEIGHT)
    {
        return;
    }

    Capture &capture = *rendering_capture;
    const int row_width = area->x2 - area->x1 + 1;
    if (capture.delta != nullptr)
    {
        if (row_width == full_size)
        {
            capture.source_pixels += row_width * (area->y2 - area->y1 + 1);
            copy_usb_rows(*capture.delta, area->y1, area->y2, colors);
        }
        return;
    }

    const int step = full_size / capture.side;
    capture.source_pixels += row_width * (area->y2 - area->y1 + 1);
    for (int y = (area->y1 + step - 1) / step * step; y <= area->y2; y += step)
    {
        const lv_color_t *row = colors + (y - area->y1) * row_width;
        uint8_t *output = capture.pixels + (y / step) * capture.side;
        for (int x = (area->x1 + step - 1) / step * step; x <= area->x2; x += step)
        {
            const lv_color_t color = row[x - area->x1];
            output[x / step] = ((LV_COLOR_GET_R(color) >> 2) << 5) |
                               ((LV_COLOR_GET_G(color) >> 3) << 2) |
                               (LV_COLOR_GET_B(color) >> 3);
        }
    }
}
