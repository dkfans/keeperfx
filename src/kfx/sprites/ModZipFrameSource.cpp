/** @file ModZipFrameSource.cpp
 *     Reads mod creature frames out of their zip. Read runs on the loader thread too,
 *     so it uses only the sealed slot table, the copied conversion table and its own locals. */
#include "pre_inc.h"
#include "kfx/sprites/ModZipFrameSource.h"
#include "kfx/sprites/CreatureFrameKey.h"
#include "bflib_sprite.h"     // struct TbHugeSprite
#include "custom_sprites.h"   // compress_raw; globals.h gives strcasecmp everywhere
#include <minizip/unzip.h>
#include <spng.h>
#include <cstring>
#include <utility>
#include "post_inc.h"

namespace {

// Same limit the registration pass applies.
constexpr size_t kPngLimit = 1024 * 1024 * 2;

struct ZipFile {
    unzFile zip;
    explicit ZipFile(const char* path) : zip(unzOpen(path)) {}
    ~ZipFile() { if (zip != nullptr) unzClose(zip); }
    ZipFile(const ZipFile&) = delete;
    ZipFile& operator=(const ZipFile&) = delete;
};

struct ZipEntry {
    unzFile zip;
    bool open;
    explicit ZipEntry(unzFile file) : zip(file), open(unzOpenCurrentFile(file) == UNZ_OK) {}
    ~ZipEntry() { if (open) unzCloseCurrentFile(zip); }
    ZipEntry(const ZipEntry&) = delete;
    ZipEntry& operator=(const ZipEntry&) = delete;
};

struct PngContext {
    spng_ctx* context = spng_ctx_new(0);
    ~PngContext() { if (context != nullptr) spng_ctx_free(context); }
    PngContext() = default;
    PngContext(const PngContext&) = delete;
    PngContext& operator=(const PngContext&) = delete;
};

int read_from_zip(spng_ctx*, void* user, void* destination, size_t length)
{
    return unzReadCurrentFile((unzFile)user, destination, (unsigned)length) != (int)length;
}

} // namespace

ModZipFrameSource::ModZipFrameSource(uint32_t first_frame_id, uint32_t slot_count,
                                     const uint8_t* conversion_table, size_t table_size)
    : m_first_frame_id(first_frame_id), m_slots(slot_count)
{
    if (conversion_table != nullptr && table_size > 0)
        m_conversion_table.assign(conversion_table, conversion_table + table_size);
}

bool ModZipFrameSource::Register(uint32_t slot, ModFrameLocation location)
{
    if (m_sealed || slot >= m_slots.size())
        return false;
    location.registered = true;
    m_slots[slot] = std::move(location);
    return true;
}

bool ModZipFrameSource::Read(uint32_t frame_id, uint8_t resolution, FrameBytes& out)
{
    if (resolution != CFR_32 || frame_id < m_first_frame_id || m_conversion_table.empty())
        return false;
    const uint32_t slot = frame_id - m_first_frame_id;
    if (slot >= m_slots.size() || !m_slots[slot].registered)
        return false;
    const ModFrameLocation& location = m_slots[slot];

    ZipFile file(location.zip_path.c_str());
    if (file.zip == nullptr)
        return false;
    unz64_file_pos position = { location.zip_dir_pos, location.zip_file_num };
    if (unzGoToFilePos64(file.zip, &position) != UNZ_OK)
        return false;
    // The zip may have been replaced on disk since it was indexed.
    // One byte more than the recorded name, so a longer stored name cannot match after truncation.
    std::vector<char> entry_name(location.entry_name.size() + 2, '\0');
    if (unzGetCurrentFileInfo64(file.zip, nullptr, entry_name.data(), (uLong)(entry_name.size() - 1), nullptr, 0, nullptr, 0) != UNZ_OK)
        return false;
    if (strcasecmp(entry_name.data(), location.entry_name.c_str()) != 0)
        return false;
    ZipEntry entry(file.zip);
    if (!entry.open)
        return false;

    PngContext png;
    if (png.context == nullptr)
        return false;
    spng_set_crc_action(png.context, SPNG_CRC_USE, SPNG_CRC_USE);
    spng_set_chunk_limits(png.context, kPngLimit, kPngLimit);
    spng_set_png_stream(png.context, read_from_zip, (void*)file.zip);
    struct spng_ihdr header;
    if (spng_get_ihdr(png.context, &header) != 0 || header.bit_depth != 8)
        return false;
    if ((int32_t)header.width < location.x + location.width || (int32_t)header.height < location.y + location.height)
        return false;
    size_t decoded_size = 0;
    if (spng_decoded_image_size(png.context, SPNG_FMT_RGBA8, &decoded_size) != 0 || decoded_size > kPngLimit)
        return false;
    std::vector<uint8_t> rgba(decoded_size);
    if (spng_decode_image(png.context, rgba.data(), decoded_size, SPNG_FMT_RGBA8, SPNG_DECODE_TRNS) != 0)
        return false;

    const size_t capacity = compress_raw_max_size(location.width, location.height);
    if (capacity == 0)
        return false;
    std::unique_ptr<uint8_t[]> bytes(new uint8_t[capacity]);
    struct TbHugeSprite sprite = {};
    sprite.Data = bytes.get();
    sprite.SWidth = header.width;
    sprite.SHeight = header.height;
    const size_t written = compress_raw(&sprite, rgba.data(), location.x, location.y, location.width, location.height,
                                        m_conversion_table.data(), capacity);
    if (written == 0)
        return false;
    out.bytes = std::move(bytes);
    out.size = (uint32_t)written;
    return true;
}
