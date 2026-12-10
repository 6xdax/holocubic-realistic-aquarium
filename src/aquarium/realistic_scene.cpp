#include "realistic_scene.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <FS.h>

namespace aquarium
{
namespace
{
static_assert(LV_COLOR_DEPTH == 16 && LV_COLOR_16_SWAP == 0 && LV_COLOR_SCREEN_TRANSP == 0 &&
              sizeof(lv_color_t) == 2, "RealisticScene requires an opaque unswapped RGB565 draw buffer");

constexpr int water_side = 120;
constexpr int water_scale = 2;
constexpr std::size_t water_bytes = water_side * water_side * 2;
constexpr int mask_stride = water_side / 8;
constexpr std::size_t mask_bytes = water_side * mask_stride;
constexpr std::size_t sprite_budget = 24 * 1024;
constexpr int sprite_pixel_bytes = 3;

uint16_t readLe16(const uint8_t *bytes)
{
    return static_cast<uint16_t>(bytes[0] | (bytes[1] << 8));
}

uint8_t *readPixels(fs::File &file, std::size_t size)
{
    auto *pixels = static_cast<uint8_t *>(std::malloc(size));
    if (pixels != nullptr && file.read(pixels, size) != size)
    {
        std::free(pixels);
        return nullptr;
    }
    return pixels;
}

uint8_t *readFixedAsset(fs::FS &storage, const char *path, std::size_t size)
{
    auto file = storage.open(path, FILE_READ);
    if (!file || file.isDirectory() || file.size() != size)
    {
        return nullptr;
    }
    return readPixels(file, size);
}

struct DrawTarget
{
    lv_area_t visible;
    lv_color_t *first;
    std::size_t stride;

    lv_color_t *row(int y) const
    {
        return first + (y - visible.y1) * stride;
    }
};

bool clipTarget(lv_draw_ctx_t *ctx, const lv_area_t &bounds, DrawTarget &target, int horizontal_shift = 0)
{
    if (ctx == nullptr || ctx->buf == nullptr || ctx->buf_area == nullptr || ctx->clip_area == nullptr)
    {
        return false;
    }

    const lv_area_t &buffer = *ctx->buf_area;
    const lv_area_t &clip = *ctx->clip_area;
    const int left = bounds.x1 + std::min(0, horizontal_shift);
    const int right = bounds.x2 + std::max(0, horizontal_shift);
    target.visible = {
        static_cast<lv_coord_t>(std::max<int>(left, std::max(clip.x1, buffer.x1))),
        std::max(bounds.y1, std::max(clip.y1, buffer.y1)),
        static_cast<lv_coord_t>(std::min<int>(right, std::min(clip.x2, buffer.x2))),
        std::min(bounds.y2, std::min(clip.y2, buffer.y2))
    };
    if (target.visible.x1 > target.visible.x2 || target.visible.y1 > target.visible.y2)
    {
        return false;
    }

    target.stride = buffer.x2 - buffer.x1 + 1;
    target.first = static_cast<lv_color_t *>(ctx->buf) +
                   (target.visible.y1 - buffer.y1) * target.stride + (target.visible.x1 - buffer.x1);
    return true;
}
}

RealisticScene::~RealisticScene()
{
    clear();
}

void RealisticScene::clear()
{
    std::free(water_);
    water_ = nullptr;
    std::free(rock_mask_);
    rock_mask_ = nullptr;
    for (auto &sprite : fish_)
    {
        std::free(sprite.pixels);
        sprite = {};
    }
    for (auto &sprite : habitat_)
    {
        std::free(sprite.pixels);
        sprite = {};
    }
}

bool RealisticScene::open(fs::FS &storage)
{
    clear();
    water_ = readFixedAsset(storage, "/aquarium/realistic/water.rgb565", water_bytes);
    if (water_ == nullptr)
    {
        return false;
    }
    rock_mask_ = readFixedAsset(storage, "/aquarium/realistic/rock.mask", mask_bytes);

    std::size_t bytes_left = sprite_budget;
    char path[sizeof("/aquarium/realistic/habitat_00.r565a")];
    for (unsigned i = 0; i < static_cast<unsigned>(Species::Count); ++i)
    {
        ::snprintf(path, sizeof(path), "/aquarium/realistic/fish_%02u.r565a", i);
        loadSprite(storage, path, fish_[i], bytes_left);
    }
    for (unsigned i = 0; i < static_cast<unsigned>(HabitatSpecies::Count); ++i)
    {
        ::snprintf(path, sizeof(path), "/aquarium/realistic/habitat_%02u.r565a", i);
        loadSprite(storage, path, habitat_[i], bytes_left);
    }
    return true;
}

void RealisticScene::loadSprite(fs::FS &storage, const char *path, Sprite &sprite, std::size_t &bytes_left)
{
    uint8_t header[8];
    auto file = storage.open(path, FILE_READ);
    if (!file || file.isDirectory() || file.read(header, sizeof(header)) != sizeof(header) ||
        std::memcmp(header, "R5A1", 4) != 0)
    {
        return;
    }
    const uint16_t source_width = readLe16(header + 4);
    const uint16_t source_height = readLe16(header + 6);
    if (source_width == 0 || source_width > width || source_height == 0 || source_height > height)
    {
        return;
    }
    const std::size_t bytes = static_cast<std::size_t>(source_width) * source_height * sprite_pixel_bytes;
    if (bytes > bytes_left || file.size() != sizeof(header) + bytes)
    {
        return;
    }

    auto *pixels = readPixels(file, bytes);
    if (pixels != nullptr)
    {
        sprite = {pixels, source_width, source_height};
        bytes_left -= bytes;
    }
}

bool RealisticScene::active() const
{
    return water_ != nullptr;
}

void RealisticScene::drawBackground(lv_draw_ctx_t *ctx, const lv_area_t &area) const
{
    drawBackdrop(ctx, area, nullptr);
}

void RealisticScene::drawReefOcclusion(lv_draw_ctx_t *ctx, const lv_area_t &area) const
{
    if (rock_mask_ != nullptr)
    {
        drawBackdrop(ctx, area, rock_mask_);
    }
}

void RealisticScene::drawBackdrop(lv_draw_ctx_t *ctx, const lv_area_t &area, const uint8_t *mask) const
{
    DrawTarget target;
    if (!active() || !clipTarget(ctx, area, target))
    {
        return;
    }

    // Anchor the 2x sampling to the viewport so clipped strips line up.
    const int right = std::min<int>(target.visible.x2, area.x1 + water_side * water_scale - 1);
    const int bottom = std::min<int>(target.visible.y2, area.y1 + water_side * water_scale - 1);
    for (int y = target.visible.y1; y <= bottom; ++y)
    {
        const int source_y = (y - area.y1) / water_scale;
        const uint8_t *source = water_ + source_y * water_side * 2;
        const uint8_t *mask_row = mask != nullptr ? mask + source_y * mask_stride : nullptr;
        lv_color_t *destination = target.row(y);
        for (int x = target.visible.x1; x <= right; ++x, ++destination)
        {
            const int source_x = (x - area.x1) / water_scale;
            if (mask_row == nullptr || (mask_row[source_x / 8] & (1u << (source_x % 8))) != 0)
            {
                destination->full = readLe16(source + source_x * 2);
            }
        }
    }
}

void RealisticScene::drawSprite(lv_draw_ctx_t *ctx, const lv_area_t &bounds, const Sprite &sprite,
                               bool faces_right, int tail_shift, int sway, lv_opa_t opacity)
{
    const int draw_width = bounds.x2 - bounds.x1 + 1;
    const int draw_height = bounds.y2 - bounds.y1 + 1;
    if (opacity == LV_OPA_TRANSP || draw_width <= 0 || draw_height <= 0)
    {
        return;
    }

    const int sway_limit = draw_width / 4;
    const int tip_shift = draw_height > 1 ? std::min(sway_limit, std::max(-sway_limit, sway)) : 0;
    DrawTarget target;
    if (!clipTarget(ctx, bounds, target, tip_shift))
    {
        return;
    }

    const int height_span = std::max(1, draw_height - 1);
    const int tail_width = tail_shift != 0 && draw_height >= 5 && draw_width >= 8 ? draw_width / 4 : 0;
    const auto sourceRow = [&](int y) -> const uint8_t * {
        if (y < 0 || y >= draw_height)
        {
            return nullptr;
        }
        const int row = (y * sprite.height + sprite.height / 2) / draw_height;
        return sprite.pixels + row * sprite.width * sprite_pixel_bytes;
    };

    for (int y = target.visible.y1; y <= target.visible.y2; ++y)
    {
        const int bend = tip_shift * (bounds.y2 - y) / height_span;
        const int row_left = bounds.x1 + bend;
        const int first_x = std::max<int>(target.visible.x1, row_left);
        const int last_x = std::min<int>(target.visible.x2, bounds.x2 + bend);
        if (first_x > last_x)
        {
            continue;
        }

        const int local_y = y - bounds.y1;
        const uint8_t *body = sourceRow(local_y);
        const uint8_t *tail = tail_width > 0 ? sourceRow(local_y - tail_shift) : body;
        lv_color_t *destination = target.row(y) + (first_x - target.visible.x1);
        for (int x = first_x; x <= last_x; ++x, ++destination)
        {
            const int local_x = x - row_left;
            // Apply horizontal mirroring before sampling and bending the rear quarter.
            const int facing_x = faces_right ? local_x : draw_width - 1 - local_x;
            const uint8_t *row = facing_x < tail_width ? tail : body;
            if (row == nullptr)
            {
                continue;
            }

            const int column = (facing_x * sprite.width + sprite.width / 2) / draw_width;
            const uint8_t *pixel = row + column * sprite_pixel_bytes;
            const unsigned alpha = (pixel[2] * opacity + 127) / 255;
            if (alpha == 0)
            {
                continue;
            }
            lv_color_t color;
            color.full = readLe16(pixel);
            *destination = alpha == LV_OPA_COVER ? color : lv_color_mix(color, *destination, alpha);
        }
    }
}

bool RealisticScene::drawFish(lv_draw_ctx_t *ctx, const lv_area_t &bounds, Species species, bool faces_right,
                             uint32_t phase_ms, lv_opa_t opacity) const
{
    const unsigned index = static_cast<unsigned>(species);
    if (index >= static_cast<unsigned>(Species::Count) || fish_[index].pixels == nullptr)
    {
        return false;
    }

    const int box_width = bounds.x2 - bounds.x1 + 1;
    const int box_height = bounds.y2 - bounds.y1 + 1;
    if (box_width <= 0 || box_height <= 0)
    {
        return true;
    }

    const Sprite &sprite = fish_[index];
    int fitted_width = box_width;
    int fitted_height = box_height;
    if (box_width * sprite.height > box_height * sprite.width)
    {
        fitted_width = std::max(1, box_height * sprite.width / sprite.height);
    }
    else
    {
        fitted_height = std::max(1, box_width * sprite.height / sprite.width);
    }

    const int left = bounds.x1 + (box_width - fitted_width) / 2;
    const int top = bounds.y1 + (box_height - fitted_height) / 2;
    const lv_area_t fitted = {static_cast<lv_coord_t>(left), static_cast<lv_coord_t>(top),
                              static_cast<lv_coord_t>(left + fitted_width - 1),
                              static_cast<lv_coord_t>(top + fitted_height - 1)};
    constexpr int tail_wave[] = {0, 1, 0, -1};
    drawSprite(ctx, fitted, sprite, faces_right, tail_wave[(phase_ms / 125) % 4], 0, opacity);
    return true;
}

bool RealisticScene::drawHabitat(lv_draw_ctx_t *ctx, const lv_area_t &bounds, HabitatSpecies species, int sway) const
{
    const unsigned index = static_cast<unsigned>(species);
    if (index >= static_cast<unsigned>(HabitatSpecies::Count) || habitat_[index].pixels == nullptr)
    {
        return false;
    }
    drawSprite(ctx, bounds, habitat_[index], true, 0, sway, LV_OPA_COVER);
    return true;
}
}
