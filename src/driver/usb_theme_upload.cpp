#include "usb_theme_upload.h"

#include "aquarium/aquarium.h"
#include "aquarium/realistic_assets.h"
#include "board_config.h"

#include <algorithm>
#include <SD.h>
#include <SPI.h>

namespace
{
namespace texture = aquarium::texture;

constexpr uint32_t tf_frequency = 20000000;
constexpr char slot_paths[][texture::path_capacity] = {
    "/aquarium/realistic/usb0", "/aquarium/realistic/usb1"
};
constexpr uint32_t legacy_commit_magic = 0x31544348; // HCT1
constexpr uint32_t commit_magic = 0x32544348;        // HCT2
constexpr uint32_t receive_timeout_ms = 10000;
constexpr uint32_t quiet_after_error_ms = 150;
constexpr unsigned chunk_capacity = 128;
constexpr unsigned file_header_size = 9;
static_assert(texture::asset_count <= 32, "The upload records each verified file in a bit mask");
constexpr uint32_t asset_mask = UINT32_MAX >> (32 - texture::asset_count);

enum class Receive
{
    Command,
    FileHeader,
    ChunkLength,
    ChunkData
};

struct Commit
{
    uint32_t magic;
    uint32_t revision;
    uint32_t files;
    uint32_t checksums[texture::asset_count];
    uint32_t digest;
};

struct Upload
{
    bool active = false;
    uint32_t last_byte_at = 0;
    unsigned slot = 0;
    Commit commit = {};
    std::size_t sprite_bytes = 0;
    Receive state = Receive::Command;
    unsigned buffered = 0;
    unsigned expected = 0;
    uint8_t buffer[chunk_capacity];
    fs::File file;
    unsigned id = 0;
    uint32_t size = 0;
    uint32_t remaining = 0;
    uint32_t expected_crc = 0;
};

SPIClass tf_spi(HSPI);
Upload upload;
bool discard_pending = false;
uint32_t discard_since = 0;

void unmountCard()
{
    SD.end();
    tf_spi.end();
}

bool mountCard()
{
    tf_spi.begin(tf_sck_pin, tf_miso_pin, tf_mosi_pin, tf_cs_pin);
    if (SD.begin(tf_cs_pin, tf_spi, tf_frequency))
    {
        return true;
    }
    unmountCard();
    return false;
}

void commitPath(char (&path)[texture::path_capacity], unsigned slot)
{
    ::snprintf(path, sizeof(path), "%s/commit.hct", slot_paths[slot]);
}

uint32_t updateCrc32(uint32_t crc, const uint8_t *data, std::size_t size)
{
    for (std::size_t i = 0; i < size; ++i)
    {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit)
        {
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
        }
    }
    return crc;
}

uint32_t commitDigest(const Commit &commit)
{
    return updateCrc32(UINT32_MAX, reinterpret_cast<const uint8_t *>(&commit),
                       offsetof(Commit, digest)) ^ UINT32_MAX;
}

bool validSize(unsigned id, uint32_t size, std::size_t sprite_bytes)
{
    if (id == texture::water_id)
    {
        return size == texture::water_bytes;
    }
    if (id == texture::mask_id)
    {
        return size == texture::mask_bytes;
    }
    return size > texture::sprite_header_bytes &&
           size - texture::sprite_header_bytes <= texture::sprite_budget - sprite_bytes &&
           (size - texture::sprite_header_bytes) % texture::sprite_pixel_bytes == 0;
}

bool verifyAsset(const char *path, unsigned id, std::size_t &sprite_bytes,
                 const uint32_t *expected_crc, uint32_t expected_size = 0)
{
    auto file = SD.open(path, FILE_READ);
    if (!file || file.isDirectory())
    {
        return false;
    }
    const auto size = file.size();
    if ((expected_size && size != expected_size) || !validSize(id, size, sprite_bytes))
    {
        return false;
    }
    uint8_t buffer[512];
    uint32_t crc = UINT32_MAX;
    for (std::size_t offset = 0; offset < size;)
    {
        const auto count = std::min(sizeof(buffer), size - offset);
        if (file.read(buffer, count) != count ||
            (offset == 0 && id >= texture::first_fish &&
             texture::spritePixelBytes(buffer) + texture::sprite_header_bytes != size))
        {
            return false;
        }
        if (expected_crc != nullptr)
        {
            crc = updateCrc32(crc, buffer, count);
        }
        offset += count;
    }
    if (expected_crc != nullptr && (crc ^ UINT32_MAX) != *expected_crc)
    {
        return false;
    }
    if (id >= texture::first_fish)
    {
        sprite_bytes += size - texture::sprite_header_bytes;
    }
    return true;
}

uint32_t slotRevision(unsigned slot)
{
    char path[texture::path_capacity];
    commitPath(path, slot);
    auto file = SD.open(path, FILE_READ);
    if (!file || file.isDirectory())
    {
        return 0;
    }
    std::size_t sprite_bytes = 0;
    uint32_t legacy[3];
    if (file.size() == sizeof(legacy))
    {
        if (file.read(reinterpret_cast<uint8_t *>(legacy), sizeof(legacy)) != sizeof(legacy) ||
            legacy[0] != legacy_commit_magic || legacy[2] != ~legacy[1])
        {
            return 0;
        }
        file.close();
        // Early uploads recorded only the revision. Check that the whole backdrop is readable.
        texture::path(path, slot_paths[slot], texture::water_id);
        return verifyAsset(path, texture::water_id, sprite_bytes, nullptr) ? legacy[1] : 0;
    }
    Commit commit;
    if (file.size() != sizeof(commit) ||
        file.read(reinterpret_cast<uint8_t *>(&commit), sizeof(commit)) != sizeof(commit) ||
        commit.magic != commit_magic || commit.revision == 0 || commit.digest != commitDigest(commit) ||
        (commit.files & ~asset_mask) || !(commit.files & (1u << texture::water_id)))
    {
        return 0;
    }
    file.close();
    for (unsigned id = 0; id < texture::asset_count; ++id)
    {
        texture::path(path, slot_paths[slot], id);
        const bool verified = commit.files & (1u << id);
        if (verified ? !verifyAsset(path, id, sprite_bytes, &commit.checksums[id]) : SD.exists(path))
        {
            return 0;
        }
    }
    return commit.revision;
}

unsigned newestSlot(uint32_t (&versions)[2])
{
    versions[0] = slotRevision(0);
    versions[1] = slotRevision(1);
    return versions[1] > versions[0] ? 1 : 0;
}

bool loadThemeOnCard()
{
    uint32_t versions[2];
    const unsigned newest = newestSlot(versions);
    const unsigned older = 1 - newest;
    return (versions[newest] && loadAquariumTheme(SD, slot_paths[newest])) ||
           (versions[older] && loadAquariumTheme(SD, slot_paths[older])) ||
           loadAquariumTheme(SD);
}

bool ensureDirectory(const char *path)
{
    if (!SD.exists(path))
    {
        return SD.mkdir(path);
    }
    auto directory = SD.open(path);
    return directory && directory.isDirectory();
}

bool removeIfPresent(const char *path)
{
    return !SD.exists(path) || SD.remove(path);
}

bool prepareSlot(unsigned slot)
{
    if (!ensureDirectory("/aquarium") || !ensureDirectory(texture::directory) ||
        !ensureDirectory(slot_paths[slot]))
    {
        return false;
    }
    // A slot becomes eligible at boot only after its commit record is written.
    char path[texture::path_capacity];
    commitPath(path, slot);
    if (!removeIfPresent(path))
    {
        return false;
    }
    for (unsigned id = 0; id < texture::asset_count; ++id)
    {
        texture::path(path, slot_paths[slot], id);
        if (!removeIfPresent(path))
        {
            return false;
        }
    }
    return true;
}

void reply(const char *status)
{
    Serial.printf("\n!HCTF1 %s\n", status);
    upload.last_byte_at = millis();
}

void finish(const char *status)
{
    upload.file.close();
    upload.active = false;
    unmountCard();
    reply(status);
}

void fail(const char *status)
{
    finish(status);
    discard_pending = true;
    discard_since = millis();
}

void beginUpload()
{
    if (!mountCard())
    {
        reply("ERR NO_CARD");
        return;
    }
    uint32_t versions[2];
    const unsigned newest = newestSlot(versions);
    upload = Upload{};
    upload.commit.magic = commit_magic;
    upload.commit.revision = versions[newest] + 1;
    upload.slot = versions[newest] == 0 ? 0 : 1 - newest;
    if (upload.commit.revision == 0 || !prepareSlot(upload.slot))
    {
        fail("ERR PREPARE");
        return;
    }
    upload.active = true;
    reply("READY");
}

uint32_t readLe32(const uint8_t *bytes)
{
    return uint32_t(bytes[0]) | uint32_t(bytes[1]) << 8 |
           uint32_t(bytes[2]) << 16 | uint32_t(bytes[3]) << 24;
}

void expect(Receive state, unsigned size)
{
    upload.state = state;
    upload.expected = size;
    upload.buffered = 0;
}

void openUploadFile()
{
    const unsigned id = upload.buffer[0];
    const uint32_t size = readLe32(upload.buffer + 1);
    if (id >= texture::asset_count || (upload.commit.files & (1u << id)) ||
        !validSize(id, size, upload.sprite_bytes))
    {
        fail("ERR BAD_FILE");
        return;
    }
    upload.id = id;
    upload.size = size;
    upload.remaining = size;
    upload.expected_crc = readLe32(upload.buffer + 5);
    char path[texture::path_capacity];
    texture::path(path, slot_paths[upload.slot], id);
    upload.file = SD.open(path, FILE_WRITE);
    if (!upload.file)
    {
        fail("ERR WRITE");
        return;
    }
    expect(Receive::Command, 0);
    reply("OK");
}

bool verifyStoredFile()
{
    char path[texture::path_capacity];
    texture::path(path, slot_paths[upload.slot], upload.id);
    upload.file.flush();
    upload.file.close();
    return verifyAsset(path, upload.id, upload.sprite_bytes, &upload.expected_crc, upload.size);
}

void writeChunk()
{
    if (upload.file.write(upload.buffer, upload.expected) != upload.expected)
    {
        fail("ERR WRITE");
        return;
    }
    upload.remaining -= upload.expected;
    if (upload.remaining == 0)
    {
        if (!verifyStoredFile())
        {
            fail("ERR VERIFY");
            return;
        }
        upload.commit.files |= 1u << upload.id;
        upload.commit.checksums[upload.id] = upload.expected_crc;
    }
    expect(Receive::Command, 0);
    reply("OK");
}

void commitUpload()
{
    if (!(upload.commit.files & (1u << texture::water_id)))
    {
        fail("ERR BAD_FILE");
        return;
    }
    char path[texture::path_capacity];
    commitPath(path, upload.slot);
    upload.commit.digest = commitDigest(upload.commit);
    {
        auto commit = SD.open(path, FILE_WRITE);
        if (!commit || commit.write(reinterpret_cast<const uint8_t *>(&upload.commit), sizeof(Commit)) != sizeof(Commit))
        {
            commit.close();
            fail("ERR COMMIT");
            return;
        }
        commit.flush();
    }
    if (slotRevision(upload.slot) != upload.commit.revision)
    {
        SD.remove(path);
        fail("ERR COMMIT");
        return;
    }

    const bool applied = loadAquariumTheme(SD, slot_paths[upload.slot]);
    if (!applied)
    {
        loadThemeOnCard();
    }
    finish(applied ? "DONE" : "DONE RESTART");
}

void acceptUploadByte(uint8_t byte)
{
    upload.last_byte_at = millis();
    switch (upload.state)
    {
    case Receive::Command:
        if (byte == 'F' && !upload.file)
        {
            expect(Receive::FileHeader, file_header_size);
        }
        else if (byte == 'D' && upload.file)
        {
            upload.state = Receive::ChunkLength;
        }
        else if (byte == 'C' && !upload.file)
        {
            commitUpload();
        }
        else
        {
            fail("ERR BAD_PACKET");
        }
        break;
    case Receive::FileHeader:
        upload.buffer[upload.buffered++] = byte;
        if (upload.buffered == upload.expected)
        {
            openUploadFile();
        }
        break;
    case Receive::ChunkLength:
        if (byte == 0 || byte > chunk_capacity || byte > upload.remaining)
        {
            fail("ERR BAD_PACKET");
        }
        else
        {
            expect(Receive::ChunkData, byte);
        }
        break;
    case Receive::ChunkData:
        upload.buffer[upload.buffered++] = byte;
        if (upload.buffered == upload.expected)
        {
            writeChunk();
        }
        break;
    }
}
}

bool loadTfAquariumTheme()
{
    if (!mountCard())
    {
        return false;
    }
    const bool loaded = loadThemeOnCard();
    unmountCard();
    return loaded;
}

void usbThemeCheckTimeout()
{
    if (upload.active && millis() - upload.last_byte_at >= receive_timeout_ms)
    {
        fail("ERR TIMEOUT");
    }
}

bool usbThemeConsume(uint8_t byte)
{
    if (upload.active)
    {
        acceptUploadByte(byte);
        return true;
    }
    if (discard_pending)
    {
        if (millis() - discard_since < quiet_after_error_ms)
        {
            discard_since = millis();
            return true;
        }
        discard_pending = false;
    }

    // The screen mirror switches baud while its separate UART session is open.
    static constexpr char request[] = "!HCTF1?\n";
    constexpr unsigned action_position = sizeof(request) - 3;
    static unsigned matched = 0;
    static bool start = false;
    static uint32_t last_prefix_at = 0;
    const uint32_t now = millis();
    if (Serial.baudRate() > 200000)
    {
        matched = 0;
        return false;
    }
    if (now - last_prefix_at >= 300)
    {
        matched = 0;
    }
    last_prefix_at = now;

    if (matched == action_position && (byte == '?' || byte == '+'))
    {
        start = byte == '+';
        ++matched;
        return true;
    }
    if (byte != request[matched])
    {
        matched = byte == request[0] ? 1 : 0;
        return matched != 0;
    }
    if (++matched == sizeof(request) - 1)
    {
        matched = 0;
        if (start)
        {
            beginUpload();
        }
        else
        {
            reply("HERE");
        }
    }
    return true;
}

bool usbThemeReceiving()
{
    return upload.active;
}
