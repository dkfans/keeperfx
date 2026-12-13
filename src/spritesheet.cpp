#include "pre_inc.h"
#include "bflib_sprite.h"
#include "bflib_filelst.h"
#include "bflib_dernc.h"
#include "globals.h"        // SYNCLOG
#include "keeper_endian.h"
#include "kfx/renderer/RendererBridge_UI.h" // RendererForgetSprites
#include <vector>
#include <memory>
#include <map>
#include <algorithm>
#include "post_inc.h"

struct TbSpriteSheet {
    std::vector<TbSprite> sprites; // needs to be contiguous to avoid crashing some code
    std::vector<std::vector<unsigned char>> data;
};

namespace {

#pragma pack(1)
#ifdef SPRITE_FORMAT_V2
    struct sprite_entry {
        uint32_t offset;
        uint16_t width;
        uint16_t height;
    };
#else
    struct sprite_entry {
        uint32_t offset;
        uint8_t width;
        uint8_t height;
    };
#endif
#pragma pack(0)

using offset_list = std::vector<std::pair<uint32_t, size_t>>;

bool load_index_file(TbSpriteSheet & sheet, offset_list & offsets, const char * filename)
{
    const auto fname = modify_data_load_filename_function(filename);
    const size_t index_size = LbFileLengthRnc(fname);
    if (index_size <= 0) return false;
    const size_t entry_size = sizeof(sprite_entry);
    if (entry_size == 0) return false;
    if ((index_size % entry_size) != 0) return false;
    const size_t num_sprites = index_size / entry_size;
    if (num_sprites == 0) return false;
    std::vector<uint8_t> raw(index_size);
    if (LbFileLoadAt(fname, raw.data()) != (long)index_size) return false;
    sheet.sprites.reserve(num_sprites);
    sheet.data.resize(num_sprites);
    offsets.reserve(num_sprites + 1);
    for (size_t i = 0; i < num_sprites; ++i) {
        const uint8_t *p = raw.data() + i * entry_size;
#ifdef SPRITE_FORMAT_V2
        const uint32_t offset = read_le32(p + 0);
        const uint16_t width  = read_le16(p + 4);
        const uint16_t height = read_le16(p + 6);
#else
        const uint32_t offset = read_le32(p + 0);
        const uint8_t  width  = p[4];
        const uint8_t  height = p[5];
#endif
        sheet.sprites.emplace_back(TbSprite{nullptr, width, height});
        offsets.emplace_back(offset, i);
    }
    return true;
}

bool load_data_file(TbSpriteSheet & sheet, offset_list & offsets, const char * filename)
{
    const auto num_sprites = sheet.sprites.size();
    const auto fname = modify_data_load_filename_function(filename);
    const size_t data_size = LbFileLengthRnc(fname);
    if (data_size <= 0) return false;
    // figure out the size of each sprite by sorting offsets
    offsets.emplace_back(data_size, num_sprites);
    std::sort(offsets.begin(), offsets.end(), [] (const auto & a, const auto & b) -> auto {
        return a.first < b.first;
    });
    std::vector<unsigned char> buffer(data_size);
    if (LbFileLoadAt(fname, buffer.data()) != data_size) return false;
    // populate sprite data
    for (size_t i = 0; i < num_sprites; ++i) {
        const auto first = buffer.begin() + offsets[i].first;
        const auto last = buffer.begin() + offsets[i + 1].first;
        const auto sprite_idx = offsets[i].second;
        auto & sprite = sheet.sprites[sprite_idx];
        auto & data = sheet.data[sprite_idx];
        data = std::vector<unsigned char>(first, last);
        sprite.Data = data.data();
    }
    return true;
}

} // local

extern "C" TbSpriteSheet * create_spritesheet()
{
    try {
        return new TbSpriteSheet();
    } catch (const std::exception & e) {
        ERRORLOG("Failed to create sprite sheet: %s", e.what());
    }
    return nullptr;
}

extern "C" TbSpriteSheet * load_spritesheet(const char * data_fname, const char * index_fname)
{
    try {
        auto sheet = std::make_unique<TbSpriteSheet>();
        offset_list offsets;
        if (!load_index_file(*sheet, offsets, index_fname)) return nullptr;
        if (!load_data_file(*sheet, offsets, data_fname)) return nullptr;
        return sheet.release();
    } catch (const std::exception & e) {
        ERRORLOG("Failed to load sprite sheet from %s %s: %s", data_fname, index_fname, e.what());
    }
    return nullptr;
}

extern "C" void free_spritesheet(TbSpriteSheet ** sheet)
{
    if (sheet && *sheet && !(*sheet)->sprites.empty()) {
        // IUIRenderer::ResolveSprite() caches handles keyed by TbSprite*; the
        // next sheet loaded can reuse this memory, so drop this sheet's entries.
        int32_t forgotten = RendererForgetSprites((*sheet)->sprites.data(), (long)(*sheet)->sprites.size());
        if (forgotten > 0) {
            SYNCDBG(7,"forgot %d cached UI sprite handle(s) before freeing a sprite sheet", (int)forgotten);
        }
    }
    if (sheet) {
        delete *sheet;
        *sheet = NULL;
    }
}

extern "C" const TbSprite * get_sprite(const TbSpriteSheet * sheet, const long index)
{
    if (!sheet) {
        return NULL;
    } else if (index >= sheet->sprites.size()) {
        return NULL;
    }
    return &sheet->sprites[index];
}

#ifdef SPRITE_FORMAT_V2
extern "C" TbBool add_sprite(TbSpriteSheet * sheet, unsigned short width, unsigned short height, int size, const void * data)
#else
extern "C" TbBool add_sprite(TbSpriteSheet * sheet, unsigned char width, unsigned char height, int size, const void * data)
#endif
{
    try {
        sheet->data.emplace_back(std::vector<unsigned char >(static_cast<const unsigned char *>(data), static_cast<const unsigned char *>(data) + size));
        const TbSprite * old_first = sheet->sprites.data();
        const size_t old_count = sheet->sprites.size();
        try {
            sheet->sprites.emplace_back(TbSprite{sheet->data.back().data(), width, height});
        } catch (...) {
            sheet->data.pop_back();
            throw;
        }
        if (old_count > 0 && sheet->sprites.data() != old_first) {
            // The sprites moved; their old addresses may be reused.
            RendererForgetSprites(old_first, (long)old_count);
        }
        return true;
    } catch (const std::exception & e) {
        ERRORLOG("Failed to add sprite: %s", e.what());
    }
    return false;
}

extern "C" long num_sprites(const TbSpriteSheet * sheet)
{
    if (!sheet) {
        return 0;
    }
    return sheet->sprites.size();
}
