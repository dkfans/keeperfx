#include "pre_inc.h"
#include "kfx/renderer/RendererManager.h"
#include "kfx/renderer/RendererManager_Internal.h"
#include "kfx/renderer/RendererSoftware.h"
#include "kfx/renderer/RendererOpenGL.h"
#include "bflib_basics.h"
#include "bflib_mouse.h"
#include "bflib_video.h"
#include "kfx/renderer/ITextRenderer.h"
#include "kfx/renderer/IUIRenderer.h"
#include "kfx/renderer/ICursorLayer.h"
#include "kfx/renderer/IWorldViewRenderer.h"
#include "kfx/renderer/ir/WorldCommands.h"
#include "kfx/lense/LensManager.h"
#include "kfx/renderer/RendererSettings.h"
#include "kfx/platform/PlatformManager.h"
#include "kfx/renderer/opengl/core/GLCaps.h"
#include "kfx/renderer/opengl/core/GLLog.h"
#include "vidmode.h"
#include <cstdio>
#include <cstring>          // memcpy (s_last_palette_rgb8 buffering)
#include <string>
#include "post_inc.h"

static IRenderer*   s_active_renderer = nullptr;
static RendererType s_active_type     = RENDERER_INVALID;
static bool         s_frame_open      = false;
static unsigned char s_draw_colour = 0;
static unsigned short s_draw_flags = 0;

static unsigned char s_last_palette_rgb8[PALETTE_SIZE];
static bool          s_have_last_palette = false;
static std::string   s_init_failure_reason;

// Allocate a backend for the requested type, or nullptr if unknown.
static IRenderer* create_renderer(RendererType type)
{
    switch (type)
    {
        case RENDERER_SOFTWARE: return new RendererSoftware();
        case RENDERER_OPENGL:   return new RendererOpenGL();
        default:                return nullptr;
    }
}

RendererType RendererResolveType(RendererType requested)
{
#ifdef KFX_NO_OPENGL
    // Built for a system without desktop OpenGL (e.g. iOS): do not try it and
    // show a fallback message on every start, use the software renderer.
    if (requested == RENDERER_OPENGL)
        return RENDERER_SOFTWARE;
#endif
    return (requested == RENDERER_AUTO) ? RENDERER_SOFTWARE : requested;
}

unsigned int RendererGetRequiredWindowFlags(RendererType type)
{
    switch (RendererResolveType(type))
    {
        // GL presents can bypass the compositor when the window exactly covers a
        // monitor, and a real display mode change does the same, so GL scales
        // into a composited desktop fullscreen window instead.
        case RENDERER_OPENGL:
        {
            unsigned int flags = KFX_WF_OPENGL | KFX_WF_KEEP_COMPOSITED | KFX_WF_DESKTOP_FULLSCREEN_ONLY;
            if (GLStartupOptions_Get().debug_context)
                flags |= KFX_WF_GL_DEBUG;
            return flags;
        }
        default:               return 0;
    }
}

int RendererInit(RendererType type)
{
    static int s_settings_initialised = 0;
    if (!s_settings_initialised) {
        RendererSettings_Reset();
        s_settings_initialised = 1;
    }

    if (s_active_renderer != nullptr)
        RendererShutdown();
    s_init_failure_reason.clear();

    RendererType resolved = RendererResolveType(type);
    IRenderer* rend = create_renderer(resolved);
    if (rend == nullptr)
    {
        ERRORLOG("Unknown renderer type %d", (int)type);
        return 0;
    }
    if (!rend->Init())
    {
        ERRORLOG("Renderer '%s' failed to initialise", rend->GetName());
        const char* reason = rend->GetInitFailureReason();
        s_init_failure_reason = reason ? reason : "";
        delete rend;
        return 0;
    }
    s_active_renderer = rend;
    s_active_type     = resolved;
    if (s_have_last_palette)
        s_active_renderer->SetDisplayPalette(s_last_palette_rgb8);
    SYNCDBG(0, "Renderer backend '%s' active", rend->GetName());
    return 1;
}

const char* RendererGetInitFailureReason(void)
{
    return s_init_failure_reason.empty() ? nullptr : s_init_failure_reason.c_str();
}

void RendererReportSoftwareFallback(const char* reason)
{
    GLERR("OpenGL could not start: %s. Switched to the software renderer.", reason);
    char message[512];
    snprintf(message, sizeof(message),
             "OpenGL could not start on this system (%s). Using the software renderer.", reason);
    error_dialog(__func__, 1, message);
}

int RendererStartup(RendererType type)
{
    const RendererType resolved = RendererResolveType(type);
    if (RendererInit(resolved))
        return 1;
    if (resolved == RENDERER_SOFTWARE)
        return 0;

    const char* failed = RendererGetInitFailureReason();
    const std::string reason = failed ? failed : "the graphics driver could not start it";

    RendererShutdown();
    LbScreenReset(false);
    PlatformManager_DestroyWindow();
    // Shown while no window exists, so it can't open behind a fullscreen one.
    RendererReportSoftwareFallback(reason.c_str());

    requested_renderer_type = RENDERER_SOFTWARE;
    if (!setup_screen_mode_zero(get_frontend_vidmode()))
        return 0;
    return RendererInit(RENDERER_SOFTWARE);
}

void RendererShutdown(void)
{
    if (s_active_renderer == nullptr)
        return;
    s_active_renderer->Shutdown();
    delete s_active_renderer;
    s_active_renderer = nullptr;
    s_active_type     = RENDERER_INVALID;
    s_frame_open      = false;
}

RendererType RendererGetActiveType(void)
{
    return s_active_type;
}

const unsigned char* RendererGetActivePalette(void)
{
    return LbPaletteGetReadonly();
}

// Palette channels are stored 6-bit (0..63) - because of VGA constraint, convert to 8-bit (0..255) for display.
TbResult RendererPaletteSet(unsigned char *palette)
{
    if (!lbScreenInitialised)
        return Lb_FAIL;
    TbResult ret = LbPaletteStore(palette);
    if (ret == Lb_SUCCESS)
    {
        const unsigned char* pal6 = LbPaletteGetReadonly();
        unsigned char rgb8[PALETTE_SIZE];
        for (int i = 0; i < PALETTE_SIZE; i++)
            rgb8[i] = RendererPaletteChannel8(pal6[i]);
        RendererSetDisplayPalette(rgb8);
        RendererSetPaletteForRenderers(pal6);
    }
    return ret;
}

void RendererSetDisplayPalette(const unsigned char *rgb8)
{
    memcpy(s_last_palette_rgb8, rgb8, PALETTE_SIZE);
    s_have_last_palette = true;
    if (s_active_renderer != nullptr)
        s_active_renderer->SetDisplayPalette(rgb8);
}

void RendererClearScreen(unsigned char colour)
{
    if (s_active_renderer != nullptr)
        s_active_renderer->ClearScreen(colour);
}

void RendererWaitIdle(void)
{
    if (s_active_renderer != nullptr)
        s_active_renderer->WaitIdle();
}

void RendererPresentFrame(void)
{
    if (s_active_renderer != nullptr) {
        s_active_renderer->PresentFrame();
    }
    LbMouseSetDrawPosition(nullptr);
}

TbBool RendererBeginFrame(void)
{
    if (!lbScreenInitialised || s_active_renderer == nullptr)
        return 0;
    if (!s_active_renderer->BeginFrame())
        return 0;
    s_frame_open = true;
    return 1;
}

TbBool RendererIsFrameOpen(void)
{
    return s_frame_open ? 1 : 0;
}

void RendererEndFrame(void)
{
    s_frame_open = false;
    if (s_active_renderer != nullptr)
        s_active_renderer->EndFrame();
}

TbBool RendererPresentImage(const struct RendererPresentImageDesc* desc)
{
    if (s_active_renderer == nullptr || desc == nullptr || desc->src == nullptr)
        return 0;
    return s_active_renderer->PresentImage(desc) ? 1 : 0;
}

void RendererPresentHugeSprite(const struct TbHugeSprite* spr, int32_t sp_len,
                               int32_t x_shift, int32_t y_shift, int32_t units_per_px)
{
    if (s_active_renderer != nullptr && spr != nullptr)
        s_active_renderer->PresentHugeSprite(spr, sp_len, x_shift, y_shift, units_per_px);
}

void RendererSubmitZoomBoxTiles(const unsigned short* tile_block_ids, int tiles_x, int tiles_y,
                                int dst_x, int dst_y, int tile_w, int tile_h)
{
    if (s_active_renderer != nullptr && tile_block_ids != nullptr)
        s_active_renderer->SubmitZoomBoxTiles(tile_block_ids, tiles_x, tiles_y,
                                              dst_x, dst_y, tile_w, tile_h);
}

TbBool RendererSubmitLandviewZoom(const unsigned char *src_buf, int src_w, int src_h,
                                  float center_map_x, float center_map_y,
                                  float screen_cx,    float screen_cy,
                                  float scale)
{
    if (s_active_renderer == nullptr || src_buf == nullptr)
        return 0;
    return s_active_renderer->SubmitLandviewZoom(src_buf, src_w, src_h, center_map_x, center_map_y,
                                                 screen_cx, screen_cy, scale) ? 1 : 0;
}

TbBool RendererCompositesMinimapBackground(void)
{
    return (s_active_renderer != nullptr) ? (TbBool)s_active_renderer->GetCapabilities().compositesMinimapBackground : 0;
}

TbBool RendererCanDraw(void)
{
    return (s_active_renderer != nullptr && s_active_renderer->CanDraw()) ? 1 : 0;
}

TbBool RendererCanPresent(void)
{
    return s_active_renderer != nullptr && s_active_renderer->CanPresent();
}

TbBool RendererScheduleScreenshot(const char* path, int fmt)
{
    return (s_active_renderer != nullptr) ? s_active_renderer->ScheduleScreenshot(path, fmt) : 0;
}

/******************************************************************************/
/* Fade-cache preservation / forced UI flip                                   */
/******************************************************************************/

static int s_fade_cache_preserve = 0;
static int s_force_ui_flip = 0;

void RendererPreserveFadeCache(int active)
{
    s_fade_cache_preserve = active;
}

int RendererIsFadeCachePreserved(void)
{
    return s_fade_cache_preserve;
}

void RendererForceUIFlipNextFrame(void)
{
    s_force_ui_flip = 1;
}

int RendererConsumeForceUIFlip(void)
{
    int v = s_force_ui_flip;
    s_force_ui_flip = 0;
    return v;
}

void RendererApplyPossessionPalette(long step, const unsigned char *main_palette)
{
    unsigned char palette[PALETTE_SIZE];
    for (int i = 0; i < PALETTE_COLORS; i++)
    {
        const unsigned char *src = &main_palette[3 * i];
        unsigned char       *dst = &palette[3 * i];
        unsigned long pix = ((step * (((long)src[0]) - 63)) / 120) + 63;
        if (pix > 63) pix = 63;
        dst[0] = (unsigned char)pix;
        pix = (step * ((long)src[1])) / 120;
        if (pix > 63) pix = 63;
        dst[1] = (unsigned char)pix;
        pix = (step * ((long)src[2])) / 120;
        if (pix > 63) pix = 63;
        dst[2] = (unsigned char)pix;
    }
    LbScreenWaitVbi();
    RendererPaletteSet(palette);
}

TbResult RendererSetupScreen(TbScreenMode mode, TbScreenCoord width, TbScreenCoord height,
    unsigned char *palette, short buffers_count, TbBool wscreen_vid)
{
    return LbScreenSetup(mode, width, height, palette, buffers_count, wscreen_vid);
}

TbResult RendererResetScreen(TbBool exiting_application)
{
    return LbScreenReset(exiting_application);
}

TbResult RendererScreenInitialize(void)
{
    return LbScreenInitialize();
}

TbResult RendererSetDoubleBuffering(TbBool state)
{
    return LbScreenSetDoubleBuffering(state);
}

TbBool RendererTextDrawResized(int posx, int posy, int units_per_px, const char *text)
{
    ITextRenderer* tr = (s_active_renderer != nullptr) ? s_active_renderer->GetTextRenderer() : nullptr;
    if (tr == nullptr)
        return false;
    return tr->DrawTextResized(posx, posy, units_per_px, text);
}

IUIRenderer* RendererGetActiveUIRenderer(void)
{
    return (s_active_renderer != nullptr) ? s_active_renderer->GetUIRenderer() : nullptr;
}

void RendererSetWorldOverlay(float ndc_z)
{
    IUIRenderer* ui = RendererGetActiveUIRenderer();
    if (ui != nullptr) ui->SetWorldOverlay(ndc_z);
}

void RendererClearWorldOverlay(void)
{
    IUIRenderer* ui = RendererGetActiveUIRenderer();
    if (ui != nullptr) ui->ClearWorldOverlay();
}

void RendererSetWorldOverlayFlat(float ndc_z)
{
    IUIRenderer* ui = RendererGetActiveUIRenderer();
    if (ui != nullptr) ui->SetWorldOverlayFlat(ndc_z);
}

void RendererClearWorldOverlayFlat(void)
{
    IUIRenderer* ui = RendererGetActiveUIRenderer();
    if (ui != nullptr) ui->ClearWorldOverlayFlat();
}

void RendererSetGameViewport(int x, int y, int w, int h)
{
    IUIRenderer* ui = RendererGetActiveUIRenderer();
    if (ui != nullptr) ui->SetGameViewport(x, y, w, h);
}

void RendererUpdateSlabTexture(const unsigned char* data, int dim)
{
    IUIRenderer* ui = RendererGetActiveUIRenderer();
    if (ui != nullptr) ui->UpdateSlabTexture(data, dim);
}

unsigned char RendererGetDrawColour(void) { return s_draw_colour; }
void RendererSetDrawColour(unsigned char colour) { s_draw_colour = colour; }

unsigned short RendererGetDrawFlags(void) { return s_draw_flags; }
void RendererSetDrawFlags(unsigned short flags) { s_draw_flags = flags; }
void RendererAddDrawFlags(unsigned short flags) { s_draw_flags |= flags; }
void RendererClearDrawFlags(unsigned short flags) { s_draw_flags &= ~flags; }
void RendererToggleDrawFlags(unsigned short flags) { s_draw_flags ^= flags; }

TbScreenCoord RendererPhysicalWidth(void)  { return lbDisplay.PhysicalScreenWidth;  }
TbScreenCoord RendererPhysicalHeight(void) { return lbDisplay.PhysicalScreenHeight; }
TbScreenCoord RendererScreenWidth(void)    { return lbDisplay.GraphicsScreenWidth;  }
TbScreenCoord RendererScreenHeight(void)   { return lbDisplay.GraphicsScreenHeight; }

void RendererApplySettings(const RendererSettings* s)
{
    if (!s) return;
    g_renderer_settings = *s;
}

const RendererSettings* RendererGetSettings(void)
{
    return &g_renderer_settings;
}

TbResult RendererPaletteGet(unsigned char *palette)
{
    return LbPaletteGet(palette);
}

static ICursorLayer* active_cursor_layer(void)
{
    return (s_active_renderer != nullptr) ? s_active_renderer->GetCursorLayer() : nullptr;
}

void CursorLayer_Draw(void)
{
    ICursorLayer* cursor = active_cursor_layer();
    if (cursor != nullptr)
        cursor->Draw();
}

void CursorLayer_Clear(void)
{
    ICursorLayer* cursor = active_cursor_layer();
    if (cursor != nullptr)
        cursor->Clear();
}

void CursorLayer_SubmitPointerSprite(const struct TbSprite* spr, int32_t x, int32_t y, int units_per_px)
{
    ICursorLayer* cursor = active_cursor_layer();
    if (cursor != nullptr)
        cursor->SubmitPointerSprite(spr, x, y, units_per_px);
}

static IWorldViewRenderer* active_world_renderer(void)
{
    return (s_active_renderer != nullptr) ? s_active_renderer->GetWorldViewRenderer() : nullptr;
}

void RendererSetPaletteForRenderers(const unsigned char* pal6)
{
    IWorldViewRenderer* world = active_world_renderer();
    if (world != nullptr)
        world->SetPaletteSource(pal6);
}

void WorldViewRenderer_BeginWorldPass(int w, int h, int vp_x, int vp_y)
{
    IWorldViewRenderer* world = active_world_renderer();
    if (world != nullptr)
        world->BeginWorldPass(w, h, vp_x, vp_y);
}

void WorldViewRenderer_DrawIsometricView(void)
{
    IWorldViewRenderer* world = active_world_renderer();
    if (world != nullptr)
        world->DrawIsometricView();
}

void WorldViewRenderer_DrawFrontView(struct Camera* cam)
{
    IWorldViewRenderer* world = active_world_renderer();
    if (world != nullptr)
        world->DrawFrontView(cam);
}

void RendererSubmitKeeperHandSprite(short x, short y, unsigned short kspr_base,
    short angle, unsigned char sprgroup, int32_t scale, TbDrawFlagsMask draw_flags)
{
    ICursorLayer* cursor = active_cursor_layer();
    if (cursor != nullptr)
        cursor->SubmitKeeperHandSprite(x, y, kspr_base, angle, sprgroup, scale, draw_flags);
}

void RendererBeginWorldSpriteCapture(int32_t bucket_idx)
{
    IWorldViewRenderer* world = active_world_renderer();
    if (world != nullptr)
        world->BeginWorldSpriteCapture(bucket_idx);
}

void RendererSubmitKeeperSprite(const struct SpriteScale* scale,
    const unsigned char* data, int src_w, int src_h, int32_t content_h,
    unsigned int draw_flags, const unsigned char* remap, int32_t sprite_id)
{
    IWorldViewRenderer* world = active_world_renderer();
    if (world != nullptr)
        world->SubmitKeeperSprite(scale, data, src_w, src_h,
                                  content_h, draw_flags, remap, sprite_id);
}

/******************************************************************************/
/* Sprite-owner tracking for the depth-fail creature outline                 */
/******************************************************************************/

static int s_current_sprite_owner         = -1;
static int s_current_sprite_wants_outline =  0;

void RendererSetCurrentSpriteContext(int player_idx, int wants_outline)
{
    s_current_sprite_owner         = player_idx;
    s_current_sprite_wants_outline = wants_outline;
}

int RendererGetCurrentSpriteOwner(void)
{
    return s_current_sprite_owner;
}

int RendererGetCurrentSpriteWantsOutline(void)
{
    return s_current_sprite_wants_outline;
}

void RendererClearKeeperSpriteAtlas(void)
{
    IWorldViewRenderer* world = active_world_renderer();
    if (world != nullptr)
        world->ClearKeeperSpriteAtlas();
}

void RendererUpdateAnimatedTiles(void)
{
    IWorldViewRenderer* world = active_world_renderer();
    if (world != nullptr)
        world->UpdateAnimatedTiles();
}

void RendererSubmitMapFadeStep(TbBool starting, float display_step, float warp_scale,
                               const unsigned char *ghost_table)
{
    if (s_active_renderer != nullptr)
        s_active_renderer->SubmitMapFadeStep(starting != 0, display_step, warp_scale, ghost_table);
}

void RendererEndMapFade(void)
{
    if (s_active_renderer != nullptr)
        s_active_renderer->EndMapFade();
}

TbBool RendererMapFadeUnavailable(void)
{
    return (s_active_renderer != nullptr && s_active_renderer->MapFadeUnavailable()) ? 1 : 0;
}

void RendererBeginOverlayCapture(OverlayCaptureKind kind)
{
    if (s_active_renderer != nullptr)
        s_active_renderer->BeginOverlayCapture(kind);
}

void RendererEndOverlayCapture(OverlayCaptureKind kind)
{
    if (s_active_renderer != nullptr)
        s_active_renderer->EndOverlayCapture(kind);
}

TbBool MapFadePass_SupportsNativeResolution(void)
{
    return (s_active_renderer != nullptr) && s_active_renderer->MapFadeSupportsNativeResolution();
}

/******************************************************************************/
/* Zoom-box ambient state                                                     */
/******************************************************************************/

static struct { int x0, y0, x1, y1; int active; } s_zoom_box_screen_rect = { 0, 0, 0, 0, 0 };

void RendererSetZoomBoxScreenRect(int x0, int y0, int x1, int y1)
{
    s_zoom_box_screen_rect.x0 = x0;
    s_zoom_box_screen_rect.y0 = y0;
    s_zoom_box_screen_rect.x1 = x1;
    s_zoom_box_screen_rect.y1 = y1;
    s_zoom_box_screen_rect.active = 1;
}

void RendererClearZoomBoxScreenRect(void)
{
    s_zoom_box_screen_rect.active = 0;
}

int RendererPointInZoomBoxScreenRect(int x, int y)
{
    if (!s_zoom_box_screen_rect.active) return 0;
    return (x >= s_zoom_box_screen_rect.x0 && x < s_zoom_box_screen_rect.x1 &&
            y >= s_zoom_box_screen_rect.y0 && y < s_zoom_box_screen_rect.y1);
}

void RendererSubmitPossessionLens(long viewport_x, long viewport_y, long viewport_w, long viewport_h)
{
    IWorldViewRenderer* world = active_world_renderer();
    if (world == nullptr)
        return;

    // The world was drawn into a full-screen capture, so a command is always
    // submitted: without one the capture would never be composited into the
    // viewport.
    IRWorldLensCmd cmd;
    cmd.active = true;
    LensManager* lm = LensManager::GetInstance();
    if (lm != nullptr)
        lm->BuildActiveGPULensCmd(viewport_w, viewport_h, cmd);
    cmd.viewport_x = viewport_x;
    cmd.viewport_y = viewport_y;
    cmd.viewport_w = viewport_w;
    cmd.viewport_h = viewport_h;
    world->SubmitPossessionLens(cmd);
}
