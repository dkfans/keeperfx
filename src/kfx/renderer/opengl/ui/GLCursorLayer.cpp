#include "pre_inc.h"
#include "kfx/renderer/opengl/ui/GLCursorLayer.h"
#include "kfx/renderer/opengl/ui/GLUIRenderer.h"
#include "kfx/renderer/opengl/world/GLWorldViewRenderer.h"
#include "bflib_sprite.h"
#include "engine_render.h"  // resolve_keepersprite_cursor_geometry()
#include "kfx/sprites/CreatureFrameKey.h"
#include "kfx/renderer/SpriteScale.h"
#include "post_inc.h"

void GLCursorLayer::SubmitPointerSprite(const struct TbSprite* spr, int32_t x, int32_t y, int units_per_px)
{

    // reject unpackable sprite.
    if (!m_ui || !spr || spr->SWidth == 0 || spr->SHeight == 0) { m_has_pointer = false; return; }
    m_pointer_handle = m_ui->ResolveSprite(spr);
    m_pointer_x = x;
    m_pointer_y = y;
    m_pointer_units_per_px = units_per_px;
    m_has_pointer = (m_pointer_handle != kInvalidSpriteHandle);
}

void GLCursorLayer::SubmitKeeperHandSprite(short x, short y, unsigned short kspr_base,
                                          short angle, unsigned char sprgroup,
                                          int32_t scale, TbDrawFlagsMask draw_flags)
{
    uint64_t cache_key = CREATURE_FRAME_KEY_NONE;
    const unsigned char* data = nullptr;
    int src_w = 0, src_h = 0;
    struct SpriteScale sprite_scale;
    if (!resolve_keepersprite_cursor_geometry(x, y, kspr_base, angle, sprgroup, (long)scale,
            &sprite_scale, &cache_key, &data, &src_w, &src_h))
    {
        return;
    }
    if (!m_world)
        return;

    m_world->BeginCursorCapture();
    m_world->SubmitKeeperSprite(&sprite_scale, data, src_w, src_h, src_h,
                                (unsigned int)draw_flags, nullptr, cache_key);
    m_world->EndCursorCapture();
}

void GLCursorLayer::Draw()
{
    DrawSnapshot(Snapshot());
}

void GLCursorLayer::Clear()
{
    m_has_pointer = false;
    m_pointer_handle = kInvalidSpriteHandle;
}

GLCursorSnapshot GLCursorLayer::Snapshot() const
{
    GLCursorSnapshot s;
    s.has_pointer = m_has_pointer;
    s.handle = m_pointer_handle;
    s.x = m_pointer_x;
    s.y = m_pointer_y;
    s.units_per_px = m_pointer_units_per_px;
    return s;
}

void GLCursorLayer::DrawSnapshot(const GLCursorSnapshot& s)
{
    if (s.has_pointer && m_ui)
        m_ui->DrawGlyphQuad(s.handle, (float)s.x, (float)s.y,
                            s.units_per_px, 1.0f, 1.0f, 1.0f, 1.0f);
}
