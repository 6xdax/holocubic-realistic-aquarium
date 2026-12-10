#ifndef AQUARIUM_REALISTIC_SCENE_H
#define AQUARIUM_REALISTIC_SCENE_H

#include "aquarium_model.h"
#include "lvgl.h"

#include <cstddef>

namespace fs
{
class FS;
}

namespace aquarium
{
class RealisticScene
{
public:
    RealisticScene() = default;
    ~RealisticScene();
    RealisticScene(const RealisticScene &) = delete;
    RealisticScene &operator=(const RealisticScene &) = delete;

    // Replaces the cache. A valid water.rgb565 enables the scene.
    bool open(fs::FS &storage);
    bool active() const;
    void drawBackground(lv_draw_ctx_t *ctx, const lv_area_t &area) const;
    void drawReefOcclusion(lv_draw_ctx_t *ctx, const lv_area_t &area) const;

    // Sources face right and are aspect-fitted inside bounds. A missing sprite returns false.
    bool drawFish(lv_draw_ctx_t *ctx, const lv_area_t &bounds, Species species, bool faces_right,
                  uint32_t phase_ms, lv_opa_t opacity) const;
    // Sway moves the tip by up to a quarter of the width. The bottom stays anchored.
    bool drawHabitat(lv_draw_ctx_t *ctx, const lv_area_t &bounds, HabitatSpecies species, int sway) const;

private:
    struct Sprite
    {
        uint8_t *pixels;
        uint16_t width;
        uint16_t height;
    };

    void clear();
    void drawBackdrop(lv_draw_ctx_t *ctx, const lv_area_t &area, const uint8_t *mask) const;
    static void loadSprite(fs::FS &storage, const char *path, Sprite &sprite, std::size_t &bytes_left);
    static void drawSprite(lv_draw_ctx_t *ctx, const lv_area_t &bounds, const Sprite &sprite,
                           bool faces_right, int tail_shift, int sway, lv_opa_t opacity);

    uint8_t *water_ = nullptr;
    uint8_t *rock_mask_ = nullptr;
    Sprite fish_[static_cast<unsigned>(Species::Count)] = {};
    Sprite habitat_[static_cast<unsigned>(HabitatSpecies::Count)] = {};
};
}

#endif
