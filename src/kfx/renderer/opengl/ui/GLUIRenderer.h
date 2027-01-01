#ifndef RENDERER_OPENGL_GLUIRENDERER_H
#define RENDERER_OPENGL_GLUIRENDERER_H

#include "kfx/renderer/IUIRenderer.h"
#include "kfx/renderer/ir/UICommands.h" // IRUILayer
#include "kfx/renderer/GpuResourceHandle.h"
#include <atomic>
#include <mutex>
#include <vector>
#include <array>
#include <unordered_map>
#include <cstdint>

class GLSpriteAtlas;
class GLTextRenderer;
class GLResourceMapper;
struct UICommandBuffers;
struct TextCommandBuffers;
struct AsianFont;

class GLUIRenderer : public IUIRenderer {
public:
    bool Init();
    void Shutdown();

    /** Also gives the atlas its liveness query, so a full atlas keeps the
     *  handles this renderer still holds. */
    void SetAtlas(GLSpriteAtlas* atlas);
    // Palette/fade-table textures: only the handle is stored, resolved fresh
    // at each point of use rather than cached as a raw GLuint, so it stays
    // valid across a reload of the underlying texture.
    void SetResourceMapper(GLResourceMapper* mapper) { m_resource_mapper = mapper; }
    void SetPaletteTexture(GpuResourceHandle tex) { m_palette_tex_handle = tex; }
    void SetFadeTableTexture(GpuResourceHandle tex) { m_fade_table_tex_handle = tex; }
    void SetScreenSize(int w, int h) { m_screen_w = w; m_screen_h = h; }
    /** Render thread: the palette of the frame being drawn (256 RGBA8
     *  entries), used for flat palette colours so they change on the same
     *  frame as everything sampling the palette texture. */
    void SetFramePalette(const unsigned char* rgba) { m_frame_palette = rgba; }
    void PaletteColour(unsigned char idx, float* r, float* g, float* b) const;
    /** For GLTextRenderer's glScissor Y-flip (top-left clip rect -> GL's
     *  bottom-left scissor origin). */
    int GetScreenWidth() const { return m_screen_w; }
    int GetScreenHeight() const { return m_screen_h; }

    // Packs into the atlas as a side effect, so every handle IUIRenderer
    // hands out is guaranteed drawable.
    SpriteHandle ResolveSprite(const struct TbSprite* spr) override;
    void OnSpritesForgotten(const std::vector<SpriteHandle>& handles) override;

    void DrawFromIR(const UICommandBuffers& ui, const TextCommandBuffers& text,
                    GLTextRenderer* text_renderer);

    void BuildQuadsFromIR(const UICommandBuffers& ui);

    /** Flush the WorldOverlay layer (depth-tested against world geometry --
     *  creature status). Call after BuildQuadsFromIR(), from
     *  RendererOpenGL::FGDrawWorldSpriteLayer(). */
    void DrawWorldSpriteLayerRT();

    /** Flush the WorldOverlayFlat layer (no depth test -- room flags,
     *  floating gold/damage text). Call from
     *  RendererOpenGL::FGDrawWorldOverlayFlatLayer(). */
    void DrawWorldOverlayFlatLayerRT();

    /** Flush the Overlay layer (drawn dead-last, over GameUI -- zoom-box
     *  corner frames/thing sprites). Call from
     *  RendererOpenGL::FGDrawFrontOverlay(), after FGDrawGameUI(). */
    void DrawFrontOverlay() override;

    /** Flush the GameUI layer, interleaved with text draws by their shared
     *  seq (same ordering DrawFromIR() always used) -- the successor to the
     *  old all-in-one DrawFromIR() for the main per-frame buffer. Call from
     *  RendererOpenGL::FGDrawGameUI(). */
    void DrawGameUILayerRT(const TextCommandBuffers& text, GLTextRenderer* text_renderer);

    /** RT: true if any run was dropped since the last call; resets the count. */
    bool TakeDroppedRuns() { const bool any = m_dropped_runs != 0; m_dropped_runs = 0; return any; }

    /** Game thread: latch a new slab background tile buffer (gui_slab,
     *  GUI_SLAB_DIMENSION -- see gui_draw.c/.h) for upload on the render
     *  thread. Stored via atomics (same handoff shape as other game-thread
     *  -> render-thread resource updates on this branch); consumed lazily,
     *  once, the next time a slab quad is actually flushed. Ported from
     *  develop's UpdateSlabTexture()/FlushPendingInit() split. */
    void UpdateSlabTexture(const unsigned char* data, int dim) override;

    /** Renderer-owned minimap pixel buffer + GPU texture upload/draw --
     *  bypasses the normal per-command IR (bulk raster data, same shape as
     *  the slab texture above), and draws its own quad directly from
     *  DrawGameUILayerRT() rather than through AppendQuadsFromIR()/m_quads,
     *  so it always composites on top of the panel-background sprites GameUI
     *  already flushed this frame (see BackendCapabilities::
     *  compositesMinimapBackground). */
    uint8_t* AcquireMinimapBuffer(int screen_x, int screen_y, int size) override;
    void SubmitMinimap(int screen_x, int screen_y, int size,
                       const int32_t* shape_start, const int32_t* shape_end) override;

    void DrawGlyphQuad(SpriteHandle glyph, float x, float y, int units_per_px,
                       float r, float g, float b, float a, bool sample_palette = true,
                       const unsigned char* cmap = nullptr);

    SpriteHandle ResolveDbcGlyph(const struct AsianFont* font, uint32_t codepoint);

    void DrawSolidRect(float x, float y, float w, float h, float r, float g, float b, float a)
    {
        draw_solid_quad(x, y, w, h, r, g, b, a);
    }

    const char* GetName() const override { return "GL-UI"; }

private:
    GLSpriteAtlas* m_atlas = nullptr;
    GLResourceMapper* m_resource_mapper = nullptr;
    GpuResourceHandle m_palette_tex_handle = kInvalidGpuResource;
    GpuResourceHandle m_fade_table_tex_handle = kInvalidGpuResource;
    GpuResourceHandle m_clut_tex_handle = kInvalidGpuResource;
    static constexpr int k_clut_rows = 128;
    int m_clut_used = 1;
    std::vector<std::array<uint8_t, 256>> m_clut_remaps;
    uint8_t m_clut_palette_snap[256 * 4] = {};
    const unsigned char* m_frame_palette = nullptr;
    int m_screen_w = 0;
    int m_screen_h = 0;

    GpuResourceHandle m_shader_sprite_handle         = kInvalidGpuResource;
    GpuResourceHandle m_shader_sprite_colored_handle = kInvalidGpuResource;
    GpuResourceHandle m_shader_remap_handle          = kInvalidGpuResource;
    GpuResourceHandle m_shader_clut_handle            = kInvalidGpuResource;
    GpuResourceHandle m_shader_solid_handle          = kInvalidGpuResource;
    // Single-quad immediate path (text glyphs, cursor). One GpuGeometryBuffer
    // handle bundles the VAO+VBO pair the mapper realizes together.
    GpuResourceHandle m_geom_handle = kInvalidGpuResource;

    /** Resolves a program handle to its raw GL id, or 0 if unresolved. */
    unsigned int ResolveShaderId(GpuResourceHandle handle) const;

    /** True for a handle whose sprite is still registered, and for every DBC
     *  glyph handle (those are never forgotten). */
    bool IsSpriteHandleLive(SpriteHandle handle) const;

    void draw_textured_quad(GpuResourceHandle shader_handle, float x, float y, float w, float h,
                            float u0, float v0, float u1, float v1,
                            float r, float g, float b, float a,
                            float remap_row = -1.0f);
    void draw_solid_quad(float x, float y, float w, float h, float r, float g, float b, float a);
    void ensure_clut_valid();
    int resolve_clut_row(const unsigned char* cmap);

    static constexpr SpriteHandle kDbcHandleBase = 0x80000000u;
    std::unordered_map<uint64_t, SpriteHandle> m_dbc_glyph_handles;
    SpriteHandle m_next_dbc_handle = kDbcHandleBase;

    struct UIQuad {
        float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        float u0 = 0, v0 = 0, u1 = 0, v1 = 0;
        float r = 1, g = 1, b = 1, a = 1;
        float ndc_z = 0.5f;
        float mode = 0.0f;
        int   remap_row = -1;
        uint32_t seq = 0;
    };

    enum PassType { PASS_SPRITE, PASS_SOLID, PASS_SLAB, PASS_COLORED, PASS_REMAP, PASS_MINIMAP, PASS_CLUT };
    static PassType classify(float mode);

    // WorldOverlay=0, WorldOverlayFlat=1, GameUI=2, Overlay=3 (matches IRUILayer).
    static constexpr int kLayerCount = 4;
    std::vector<UIQuad> m_quads[kLayerCount]; // RT: per-frame scratch, built by BuildQuadsFromIR()

    // Game viewport rect for this frame, captured by BuildQuadsFromIR().
    int  m_game_vp_x = 0;
    int  m_game_vp_y = 0;
    int  m_game_vp_w = 0;
    int  m_game_vp_h = 0;
    bool m_game_vp_set = false;

    /** walks every IR command kind in cross-kind seq order, converts each to 1 UIQuad (2
     *  for slab backgrounds: an opaque backing quad + the tiled quad), and
     *  appends into out[cmd.layer]. */
    void AppendQuadsFromIR(const UICommandBuffers& ui, std::vector<UIQuad> (&out)[kLayerCount]);

    /** Batched flush of one layer's quads (world layers -- no text
     *  interleaving needed, text never carries WorldOverlay/WorldOverlayFlat
     *  ambient state). Clears `quads` when done. */
    void FlushQuadLayer(std::vector<UIQuad>& quads, bool depth_test);

    /** Flush one run of same-PassType quads as a single batched draw call --
     *  the actual GL work (bind program/textures, build the shared scratch
     *  vertex buffer, glDrawArrays). Shared by FlushQuadLayer() and
     *  DrawGameUIQuadsInterleaved()'s text-interleaved walk. */
    void FlushQuadRun(const std::vector<UIQuad>& run, PassType pass, int remap_row);

    static const char* PassTypeName(PassType pass);
    /** Logs once per pass type why a run was not drawn: "<what> <why>". */
    void ReportDroppedRun(PassType pass, size_t quad_count, const char* what, const char* why);
    uint32_t m_dropped_run_logged = 0; // RT: one bit per PassType
    uint32_t m_dropped_runs = 0;       // RT: runs dropped since the last TakeDroppedRuns()

    /** Merge+batch+draw one GameUI-shaped quad vector interleaved with text
     *  by seq -- shared by DrawGameUILayerRT() (the real per-frame path) and
     *  DrawFromIR() (a local one-shot vector). Clears `quads` when done. */
    void DrawGameUIQuadsInterleaved(std::vector<UIQuad>& quads, const TextCommandBuffers& text,
                                    GLTextRenderer* text_renderer);

    // Batched-layer scratch VAO/VBO -- separate from m_geom_handle (the
    // single-quad immediate path) since a batch run can be many quads.
    static constexpr int kBatchVertexCapacity = 4096;
    GpuResourceHandle m_batch_geom_handle = kInvalidGpuResource;

    GpuResourceHandle m_slab_tex_handle = kInvalidGpuResource;
    int m_slab_dim = 0; // RT: dimension of the currently-uploaded texture, 0 = none yet
    // GT->RT handoff. A copy: the game can free its slab data before the upload runs.
    std::mutex m_slab_mutex;
    std::vector<uint8_t> m_slab_pending;
    int m_slab_pending_dim = 0;

    void FlushPendingSlabUpload();

    // Minimap: 2-slot CPU buffer -- AcquireMinimapBuffer() hands out
    // slot[m_minimap_write_idx] each frame; SubmitMinimap() records that slot
    // in the frame's IRUIMinimapCmd and flips to the other slot, so the game
    // thread can safely start refilling next frame's buffer while the render
    // thread is still uploading the one it just recorded. Matches the one-
    // frame-of-overlap PresentFrame()'s WaitForCompletion() already bounds
    // for every other GT->RT handoff on this branch.
    std::vector<uint8_t> m_minimap_cpu_buf[2];
    int m_minimap_cpu_size = 0;   // GT: current buffer side length (both slots)
    int m_minimap_write_idx = 0;  // GT: slot AcquireMinimapBuffer() currently hands out
    GpuResourceHandle m_minimap_tex_handle = kInvalidGpuResource;
    int m_minimap_tex_size = 0; // RT: currently-allocated texture side length, 0 = none yet

    /** RT: uploads buffer `slot` into the minimap texture. */
    bool UploadMinimap(int slot, int size);
};

#endif // RENDERER_OPENGL_GLUIRENDERER_H
