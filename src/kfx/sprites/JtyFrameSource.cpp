/** @file JtyFrameSource.cpp
 *     Reads the original creature frame table and frame data. */
#include "pre_inc.h"
#include "kfx/sprites/JtyFrameSource.h"
#include "kfx/sprites/CreatureFrameKey.h"
#include "kfx/sprites/SpritesLog.h"
#include "bflib_dernc.h"    // the table may be RNC packed
#include "bflib_endian.h"
#include <cstring>
#include "post_inc.h"

namespace {

/** Reads a whole table file, unpacking RNC. Empty on failure. */
std::vector<uint8_t> read_table(const char* path)
{
    const int32_t length = (int32_t)LbFileLengthRnc(path);
    if (length <= 0)
        return {};
    // Same slack the game's data loader gives the in-place unpacker.
    std::vector<uint8_t> contents((size_t)length + 512);
    if (LbFileLoadAt(path, contents.data()) != length)
        return {};
    contents.resize((size_t)length);
    return contents;
}

#ifdef SPRITE_FORMAT_V2
// This table is stored already in the in-memory layout.
std::vector<KeeperSprite> parse_table(const std::vector<uint8_t>& contents)
{
    std::vector<KeeperSprite> meta(contents.size() / sizeof(KeeperSprite));
    if (!meta.empty())
        memcpy(meta.data(), contents.data(), meta.size() * sizeof(KeeperSprite));
    return meta;
}
#else
/** One record of creature.tab, as stored on disk. */
struct KeeperSpriteDisk {
    uint32_t DataOffset;
    uint8_t SWidth;
    uint8_t SHeight;
    uint8_t FrameWidth;
    uint8_t FrameHeight;
    uint8_t Rotable;
    uint8_t FramesCount;
    uint8_t FrameOffsW;
    uint8_t FrameOffsH;
    int16_t offset_x;
    int16_t offset_y;
};
static_assert(sizeof(KeeperSpriteDisk) == 16, "creature.tab record size");

std::vector<KeeperSprite> parse_table(const std::vector<uint8_t>& contents)
{
    std::vector<KeeperSprite> meta(contents.size() / sizeof(KeeperSpriteDisk));
    for (size_t i = 0; i < meta.size(); i++) {
        KeeperSpriteDisk disk;
        memcpy(&disk, contents.data() + i * sizeof(disk), sizeof(disk));
        KeeperSprite& frame = meta[i];
        frame.DataOffset = u32le(disk.DataOffset);
        frame.SWidth = disk.SWidth;
        frame.SHeight = disk.SHeight;
        frame.FrameWidth = disk.FrameWidth;
        frame.FrameHeight = disk.FrameHeight;
        frame.Rotable = disk.Rotable;
        frame.FramesCount = disk.FramesCount;
        frame.FrameOffsW = disk.FrameOffsW;
        frame.FrameOffsH = disk.FrameOffsH;
        frame.offset_x = u16le(disk.offset_x);
        frame.offset_y = u16le(disk.offset_y);
        frame.shadow_offset = 0;
        frame.frame_flags = 0;
    }
    if (contents.size() % sizeof(KeeperSpriteDisk) != 0)
        SPRITESWARN("Creature frame table has an unexpected size");
    return meta;
}
#endif

} // namespace

bool JtyFrameSource::Open(const char* table_path, const char* frames_path, std::vector<KeeperSprite>& out_meta)
{
    out_meta = parse_table(read_table(table_path));
    if (out_meta.empty()) {
        SPRITESERROR("Could not load the creature frame table \"%s\"", table_path);
        return false;
    }
    m_file = LbFileOpen(frames_path, Lb_FILE_MODE_READ_ONLY);
    if (!m_file) {
        SPRITESERROR("Could not open the creature frame file \"%s\"", frames_path);
        return false;
    }
    m_frames_path = frames_path;
    m_owner_thread = std::this_thread::get_id();
    m_offsets.clear();
    m_offsets.reserve(out_meta.size() + 1);
    for (const KeeperSprite& frame : out_meta)
        m_offsets.push_back((uint32_t)frame.DataOffset);
    // A frame ends where the next one starts; the last one ends with the file.
    m_offsets.push_back((uint32_t)LbFileLengthHandle(m_file));
    return true;
}

bool JtyFrameSource::Read(uint32_t frame_id, uint8_t resolution, FrameBytes& out)
{
    if (resolution != CFR_32 || (size_t)frame_id + 1 >= m_offsets.size())
        return false;
    const uint32_t start = m_offsets[frame_id];
    const uint32_t end = m_offsets[frame_id + 1];
    if (end < start || end > m_offsets.back())
        return false;
    const uint32_t size = end - start;
    out.bytes.reset(new uint8_t[size]);
    out.size = size;
    // A file position cannot be shared between threads; a frame is small enough to reopen per read.
    const bool owner = std::this_thread::get_id() == m_owner_thread;
    const TbFileHandle file = owner ? m_file : LbFileOpen(m_frames_path.c_str(), Lb_FILE_MODE_READ_ONLY);
    if (!file)
        return false;
    const bool ok = LbFileSeek(file, start, Lb_FILE_SEEK_BEGINNING) >= 0
        && LbFileRead(file, out.bytes.get(), size) == (int)size;
    if (!owner)
        LbFileClose(file);
    return ok;
}

JtyFrameSource::~JtyFrameSource()
{
    if (m_file)
        LbFileClose(m_file);
}
