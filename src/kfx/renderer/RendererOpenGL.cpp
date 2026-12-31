#include "pre_inc.h"
#include "kfx/renderer/RendererOpenGL.h"
#include "bflib_basics.h"
#include "globals.h"        // ERRORLOG/SYNCDBG
#include "bflib_video.h"    // lbDisplay
#include "kfx/platform/IPlatform.h"
#include "kfx/platform/IWindowSystem.h"
#include "kfx/platform/IGLContext.h"
#include "kfx/renderer/opengl/core/GLFunctions.h"
#include "kfx/renderer/opengl/core/GLCaps.h"
#include "kfx/renderer/opengl/core/GLLog.h"
#include "kfx/renderer/opengl/core/GLErrors.h"
#include "kfx/renderer/opengl/atlas/GLSpriteAtlas.h"
#include "kfx/renderer/opengl/ui/GLUIRenderer.h"
#include "kfx/renderer/opengl/ui/GLTextRenderer.h"
#include "kfx/renderer/opengl/ui/GLCursorLayer.h"
#include "kfx/renderer/opengl/atlas/GLTileAtlas.h"
#include "kfx/renderer/opengl/world/GLWorldViewRenderer.h"
#include "kfx/renderer/opengl/passes/GLMapFadePass.h"
#include "kfx/renderer/opengl/atlas/GLPaletteIndexLookup.h"
#include "kfx/renderer/opengl/passes/GLImagePresentPass.h"
#include "bflib_vidraw.h"  // LbHugeSpriteDraw
#include "kfx/renderer/opengl/passes/GLZoomBoxTilesPass.h"
#include "kfx/renderer/opengl/core/GLResourceMapper.h"
#include "kfx/renderer/GpuResourceHandle.h"
#include "kfx/renderer/GpuResourceDesc.h"
#include "kfx/renderer/RendererFrameCounter.h"
#include "kfx/renderer/RenderTaskProducerRegistry.h"
#include "kfx/renderer/ir/UICommands.h"
#include "kfx/renderer/ir/TextCommands.h"
#include "kfx/renderer/ir/WorldCommands.h"
#include "kfx/renderer/RenderThreadManager.h"
#include "kfx/renderer/RendererThread.h"
#include "kfx/renderer/RenderGraph.h"
#include "kfx/renderer/RendererManager.h"
#include "kfx/profiling/KfxProfiling.h"
#include "engine_textures.h" // block_ptrs[] -- tile atlas build-ready check
#include "vidmode.h" // pixmap.fade_tables
#include "front_simple.h" // engine_palette
#include "bflib_mouse.h" // LbMouseOnBeginSwap/EndSwap -- submits the cursor sprite around present
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h> // IMG_SavePNG (screenshots), Todo : move to platform layer
#include <atomic>
#include <cstring>
#include <string>
#include <vector>
#include "post_inc.h"

struct GLFrameData {
    UICommandBuffers    ui_cmds;
    TextCommandBuffers  text_cmds;
    WorldCommandBuffers world_cmds;
    uint32_t            frame_seq = 0;

    UICommandBuffers    parchment_ui_cmds;
    TextCommandBuffers  parchment_text_cmds;

    UICommandBuffers    swipe_cmds;

    UICommandBuffers    tooltip_ui_cmds;
    TextCommandBuffers  tooltip_text_cmds;

    int32_t screen_w = 0;
    int32_t screen_h = 0;

    // Offscreen target the frame is drawn into at screen_w x screen_h.
    GpuResourceHandle screen_rt = kInvalidGpuResource;

    // Window drawable height and where the frame goes in it (top-left origin).
    int32_t drawable_w = 0;
    int32_t drawable_h = 0;
    int32_t present_x = 0;
    int32_t present_y = 0;
    int32_t present_w = 0;
    int32_t present_h = 0;

    // The frame number this GLFrameData was sealed under
    uint64_t sealed_frame_number = 0;

    bool          palette_dirty = false;
    unsigned char palette_rgba[256 * 4] = {};
    // Palette index the frame is cleared to, as RendererClearScreen() fills the software screen.
    unsigned char clear_index = 0;

    GLCursorSnapshot cursor_snapshot;
};

static void frame_clear_colour(const GLFrameData& fd, GLfloat* rgba)
{
    const unsigned char* c = &fd.palette_rgba[fd.clear_index * 4];
    rgba[0] = c[0] / 255.0f;
    rgba[1] = c[1] / 255.0f;
    rgba[2] = c[2] / 255.0f;
    rgba[3] = 1.0f;
}

struct RendererOpenGL::Impl {
    GLSpriteAtlas      atlas;
    GLUIRenderer       ui;
    GLTextRenderer     text;
    GLCursorLayer      cursor;
    GLTileAtlas        world_atlas;
    GLWorldViewRenderer world;
    GLMapFadePass      mapfade;
    GLImagePresentPass imgpresent;
    GLZoomBoxTilesPass zoomboxtiles;

    // Game thread: PresentHugeSprite() scratch -- sprite pixels, and its coverage.
    std::vector<unsigned char> huge_sprite_pixels;
    std::vector<unsigned char> huge_sprite_coverage;

    GLResourceMapper   resource_mapper;
    GLCaps             caps;
    GpuResourceHandle  palette_tex_handle    = kInvalidGpuResource;
    GpuResourceHandle  fade_table_tex_handle = kInvalidGpuResource;
    GLPaletteIndexLookup palette_index_lookup;

    bool fade_tables_refreshed = false;

    RenderThreadManager thread_mgr;
    GLFrameData frames[2];
    int write_idx  = 0; // which frames[] slot Submit* is currently appending into
    int render_idx = 0; // which frames[] slot the render thread is consuming (only valid between Signal() and the matching WaitForCompletion())

    std::atomic<uint64_t> completed_frames{0}; // render thread writes, game thread reads

    bool init_ok         = false; // set by render_thread_init(), read after Start() returns
    bool functions_loaded = false; // guards render_thread_cleanup() from calling gl* before GLFunctions_Load() ran

    bool          fg_lens_captured      = false;

    std::string screenshot_path;
    int         screenshot_fmt = 0;

    int swap_interval = -1; // render thread: interval last applied to the context

    bool    check_gl_errors = false; // render thread: frame-end glGetError, debug context option only
    uint8_t reported_gl_errors = 0;  // render thread: one bit per GLErrorSlot
    uint32_t reported_failed_passes = 0; // render thread: one bit per FGPass

    GpuResourceHandle screen_rt_handle = kInvalidGpuResource;
    int32_t           screen_rt_w = 0;
    int32_t           screen_rt_h = 0;
    int32_t           warned_screen_w = 0; // last size reported as over the driver limit
    int32_t           warned_screen_h = 0;

    void EnsureScreenTarget(int32_t w, int32_t h);
    void BindScreenTarget(const GLFrameData& fd);
    void PresentScreenTarget(const GLFrameData& fd);
};

// Game thread.
void RendererOpenGL::Impl::EnsureScreenTarget(int32_t w, int32_t h)
{
    if (w <= 0 || h <= 0)
        return;
    if (screen_rt_handle != kInvalidGpuResource && screen_rt_w == w && screen_rt_h == h)
        return;
    const int32_t limit = GLCaps_MaxScreenSide(caps);
    if ((w > limit || h > limit) && (w != warned_screen_w || h != warned_screen_h))
    {
        GLERR("The chosen resolution %dx%d is larger than this graphics driver can draw (limit %d); "
              "the picture may be cut off. Choose a smaller resolution.", (int)w, (int)h, (int)limit);
        warned_screen_w = w;
        warned_screen_h = h;
    }
    GpuRenderTargetDesc desc;
    desc.width = w;
    desc.height = h;
    desc.attachments = {
        { GpuTextureFormat::RGBA8, false },
        { GpuTextureFormat::Depth24Stencil8, true },
    };
    desc.debug_name = "screen";
    desc.screen_sized = true;
    if (screen_rt_handle == kInvalidGpuResource)
        screen_rt_handle = resource_mapper.RequestCreateRenderTarget(desc);
    else
        screen_rt_handle = resource_mapper.RequestReloadRenderTarget(screen_rt_handle, desc);
    screen_rt_w = w;
    screen_rt_h = h;
}

void RendererOpenGL::Impl::BindScreenTarget(const GLFrameData& fd)
{
    const GLRenderTarget* rt = (fd.screen_rt != kInvalidGpuResource)
        ? resource_mapper.ResolveRenderTarget(fd.screen_rt) : nullptr;
    const GLuint fbo = (rt != nullptr) ? rt->fbo : 0;
    resource_mapper.SetScreenFramebuffer(fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);
}

// Copies the finished frame into its place in the window.
void RendererOpenGL::Impl::PresentScreenTarget(const GLFrameData& fd)
{
    const GLuint fbo = resource_mapper.GetScreenFramebuffer();
    if (fbo == 0 || fd.screen_w <= 0 || fd.screen_h <= 0 || fd.present_w <= 0 || fd.present_h <= 0)
        return;

    const int dst_x = fd.present_x;
    const int dst_w = fd.present_w;
    const int dst_h = fd.present_h;
    const int dst_y = fd.drawable_h - fd.present_y - fd.present_h;

    GLfloat clear_colour[4];
    glGetFloatv(GL_COLOR_CLEAR_VALUE, clear_colour);
    const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
    glDisable(GL_SCISSOR_TEST);

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, 0);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, fbo);
    glViewport(0, 0, fd.drawable_w, fd.drawable_h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    glBlitFramebuffer(0, 0, fd.screen_w, fd.screen_h,
                      dst_x, dst_y, dst_x + dst_w, dst_y + dst_h,
                      GL_COLOR_BUFFER_BIT, GL_NEAREST);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo);

    glClearColor(clear_colour[0], clear_colour[1], clear_colour[2], clear_colour[3]);
    if (scissor)
        glEnable(GL_SCISSOR_TEST);
}

// GL_KHR_debug callback. May run on driver threads; the Lb*Log path is locked.
static void APIENTRY GLDebugCallback(GLenum source, GLenum type, GLuint id, GLenum severity,
    GLsizei /*length*/, const GLchar* message, const void* /*userParam*/)
{
    // Ignore noisy, harmless notifications (buffer usage hints, etc.) --
    // same ids develop's own callback filters.
    if (id == 131169 || id == 131185 || id == 131218 || id == 131204)
        return;

    const char* src = source == GL_DEBUG_SOURCE_API             ? "API"
                     : source == GL_DEBUG_SOURCE_WINDOW_SYSTEM   ? "WindowSys"
                     : source == GL_DEBUG_SOURCE_SHADER_COMPILER ? "ShaderCompiler"
                     : source == GL_DEBUG_SOURCE_THIRD_PARTY     ? "3rdParty"
                     : source == GL_DEBUG_SOURCE_APPLICATION     ? "Application"
                     : source == GL_DEBUG_SOURCE_OTHER           ? "Other"
                                                                  : "Unknown";
    const char* tp = type == GL_DEBUG_TYPE_ERROR               ? "Error"
                    : type == GL_DEBUG_TYPE_DEPRECATED_BEHAVIOR ? "Deprecated"
                    : type == GL_DEBUG_TYPE_UNDEFINED_BEHAVIOR  ? "Undefined"
                    : type == GL_DEBUG_TYPE_PORTABILITY         ? "Portability"
                    : type == GL_DEBUG_TYPE_PERFORMANCE         ? "Performance"
                    : type == GL_DEBUG_TYPE_MARKER              ? "Marker"
                    : type == GL_DEBUG_TYPE_OTHER               ? "Other"
                                                                 : "Unknown";
    if (severity == GL_DEBUG_SEVERITY_HIGH)
        GLERR("Graphics driver reported: %s (%s/%s id=%u)", message, src, tp, id);
    else
        GLWARN("Graphics driver reported: %s (%s/%s id=%u)", message, src, tp, id);
}

RendererOpenGL::RendererOpenGL() = default;

RendererOpenGL::~RendererOpenGL()
{
    Shutdown();
}

// Render thread or game thread, before init_ok is read.
void RendererOpenGL::fail_init(const char* reason)
{
    if (m_init_failure.empty())
        m_init_failure = reason;
    if (m_impl != nullptr)
        m_impl->init_ok = false;
}

bool RendererOpenGL::Init()
{
    m_init_failure.clear();
    IWindowSystem* ws = GetPlatform()->GetWindowSystem();
    if (ws == nullptr || !ws->HasWindow())
    {
        fail_init("the game window was not ready");
        ERRORLOG("RendererOpenGL::Init: no window (startup ordering invariant violated -- "
                 "the window must exist before RendererInit() runs)");
        return false;
    }

#ifndef NDEBUG
    if (GLStartupOptions_Get().fail == GLFailStage::Context)
    {
        GLERR("OpenGL context creation forced to fail by -glfail context.");
        fail_init("the graphics driver could not create an OpenGL 3.3 context");
        return false;
    }
#endif
    m_gl_context = ws->CreateGLContext();
    if (!m_gl_context)
    {
        GLERR("Could not create an OpenGL 3.3 context. The game will switch to software. (%s)", SDL_GetError());
        fail_init("the graphics driver could not create an OpenGL 3.3 context");
        return false;
    }

    ws->ShowWindow();

    if (!m_gl_context->ReleaseCurrent())
    {
        fail_init("the graphics driver could not hand the OpenGL context to the render thread");
        m_gl_context.reset();
        return false;
    }

    m_impl = new Impl();

    m_impl->thread_mgr.Start(
        [this]{ render_thread_init(); },
        [this]{ render_thread_work(); },
        [this]{ render_thread_present(); },
        [this]{ render_thread_cleanup(); });

    if (!m_impl->init_ok)
    {

        m_impl->thread_mgr.Stop();
        delete m_impl;
        m_impl = nullptr;
        m_gl_context.reset(); // already destroyed by render_thread_cleanup()
        return false;
    }

    return true;
}

void RendererOpenGL::Shutdown()
{
    if (m_impl != nullptr)
    {
        m_impl->thread_mgr.Stop(); // runs render_thread_cleanup() on the render thread, joins
        delete m_impl;
        m_impl = nullptr;
    }
    m_gl_context.reset();
}

// Render thread. Everything that creates or touches GL state lives here so
// it all runs on the thread that ends up owning the context.
void RendererOpenGL::render_thread_init()
{
    if (!m_gl_context->MakeCurrent())
    {
        fail_init("the graphics driver could not make the OpenGL context current");
        return;
    }

    if (!GLFunctions_Load(m_gl_context->GetProcLoader()))
    {
        GLERR("The graphics driver is missing OpenGL functions the game needs. Switching to software.");
        fail_init("the graphics driver is missing OpenGL functions the game needs");
        return;
    }
    m_impl->functions_loaded = true;

    KFX_GPU_CTX_CREATE();

    GLCaps& caps = m_impl->caps;
    auto gl_str = [](GLenum e) { const GLubyte* s = glGetString(e); return std::string(s ? (const char*)s : "?"); };
    caps.vendor   = gl_str(GL_VENDOR);
    caps.renderer = gl_str(GL_RENDERER);
    caps.version  = gl_str(GL_VERSION);
    GLint v = 0;
    glGetIntegerv(GL_MAJOR_VERSION, &v); caps.major = v;
    glGetIntegerv(GL_MINOR_VERSION, &v); caps.minor = v;
    if (caps.major == 0)
    {
        glGetError(); // pre-3.0 contexts reject GL_MAJOR_VERSION
        int major = 0, minor = 0;
        if (sscanf(caps.version.c_str(), "%d.%d", &major, &minor) == 2)
        {
            caps.major = major;
            caps.minor = minor;
        }
    }
    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &v); caps.max_texture_size = v;
    glGetIntegerv(GL_MAX_ARRAY_TEXTURE_LAYERS, &v); caps.max_array_layers = v;
    glGetIntegerv(GL_MAX_RENDERBUFFER_SIZE, &v); caps.max_renderbuffer_size = v;
    GLint dims[2] = {0, 0};
    glGetIntegerv(GL_MAX_VIEWPORT_DIMS, dims);
    caps.max_viewport_w = dims[0];
    caps.max_viewport_h = dims[1];
    caps.has_khr_debug = GLAD_GL_KHR_debug != 0;
    GLint context_flags = 0;
    glGetIntegerv(GL_CONTEXT_FLAGS, &context_flags);
    caps.debug_context = (context_flags & GL_CONTEXT_FLAG_DEBUG_BIT) != 0;

#ifndef NDEBUG
    const GLStartupOptions& opts = GLStartupOptions_Get();
    if (opts.caps_low)
        GLCaps_ApplyLow(caps);
    if (opts.fail == GLFailStage::Version) { caps.major = 3; caps.minor = 1; }
    if (opts.fail == GLFailStage::Limits)  { caps.max_texture_size = 1024; caps.max_array_layers = 16; }
#endif

    GLLOG("Graphics card: %s, %s, OpenGL %d.%d. Largest texture %d, texture layers %d. (GL_VERSION \"%s\")",
          caps.vendor.c_str(), caps.renderer.c_str(), (int)caps.major, (int)caps.minor,
          (int)caps.max_texture_size, (int)caps.max_array_layers, caps.version.c_str());
#ifndef NDEBUG
    if (opts.caps_low || opts.fail != GLFailStage::None)
        GLLOG("Limits above are forced by -glcaps or -glfail for testing.");
#endif

    const std::string hard = GLCaps_CheckHard(caps);
    if (!hard.empty())
    {
        GLERR("OpenGL could not start: %s. Switching to the software renderer. (GL_VERSION \"%s\", max texture %d, layers %d)",
              hard.c_str(), caps.version.c_str(), (int)caps.max_texture_size, (int)caps.max_array_layers);
        fail_init(hard.c_str());
        return;
    }

    if (GLCaps_IsCpuDriver(caps.renderer))
    {
        if (!GLStartupOptions_Get().allow_cpu_driver)
        {
            GLERR("OpenGL could not start: \"%s\" draws on the processor, not a graphics card. "
                  "Switching to the software renderer. -glallowcpu forces OpenGL.", caps.renderer.c_str());
            fail_init("there is no graphics card driver, so OpenGL would run very slowly on the processor");
            return;
        }
        GLWARN("\"%s\" draws on the processor; using OpenGL anyway because of -glallowcpu.", caps.renderer.c_str());
    }

    const int32_t screen_w = (int32_t)RendererPhysicalWidth();
    const int32_t screen_h = (int32_t)lbDisplay.PhysicalScreenHeight;
    const int32_t max_side = GLCaps_MaxScreenSide(caps);
    if (screen_w > max_side || screen_h > max_side)
    {
        char reason[160];
        snprintf(reason, sizeof(reason), "the screen is larger than this graphics driver can draw (%dx%d, limit %d)",
                 (int)screen_w, (int)screen_h, (int)max_side);
        GLERR("OpenGL could not start: %s. Switching to the software renderer.", reason);
        fail_init(reason);
        return;
    }

    if (caps.has_khr_debug)
    {
        glEnable(GL_DEBUG_OUTPUT);
        glDebugMessageCallback(GLDebugCallback, nullptr);
        if (caps.debug_context)
        {
            glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_TRUE);
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, nullptr, GL_FALSE);
        }
        else
        {
            glDisable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DONT_CARE, 0, nullptr, GL_FALSE);
            glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_HIGH, 0, nullptr, GL_TRUE);
        }
    }
    GLLOG("Driver messages: %s.",
          !caps.has_khr_debug ? "not available on this driver"
          : caps.debug_context ? "debug context, all warnings and errors, synchronous"
          : "serious errors only");
    if (GLStartupOptions_Get().debug_context && !caps.debug_context)
        GLWARN("A debug context was asked for, but the driver did not provide one. Only serious driver errors are logged.");
    m_impl->check_gl_errors = GLStartupOptions_Get().debug_context;

    m_impl->atlas.SetResourceMapper(&m_impl->resource_mapper);
    m_impl->atlas.SetMaxSize(caps.max_texture_size);
    m_impl->ui.SetResourceMapper(&m_impl->resource_mapper);
    if (!m_impl->atlas.Init() || !m_impl->ui.Init())
    {
        GLERR("Could not create the interface sprite atlas or its shaders. Switching to software.");
        fail_init("the interface graphics could not be created");
        return;
    }

    unsigned char black_palette[256 * 4] = {};
    for (int i = 0; i < 256; ++i)
        black_palette[i * 4 + 3] = 255; // alpha opaque, RGB stays zeroed

    GpuTextureDesc palette_desc;
    palette_desc.width = 256;
    palette_desc.height = 1;
    palette_desc.format = GpuTextureFormat::RGBA8;
    palette_desc.min_filter = GpuTextureFilter::Nearest;
    palette_desc.mag_filter = GpuTextureFilter::Nearest;
    palette_desc.wrap = GpuTextureWrap::Clamp;
    palette_desc.initial_pixels.assign(black_palette, black_palette + sizeof(black_palette));
    palette_desc.debug_name = "palette";
#ifndef NDEBUG
    if (GLStartupOptions_Get().fail == GLFailStage::Texture)
        m_impl->resource_mapper.SetForceTextureFailure("palette");
#endif
    m_impl->palette_tex_handle = m_impl->resource_mapper.RequestCreateTexture(palette_desc);
    if (m_impl->resource_mapper.ResolveTexture(m_impl->palette_tex_handle) == nullptr)
    {
        GLERR("Could not create the palette texture. Switching to software.");
        fail_init("a required texture could not be created");
        return;
    }

    // 256x64 R8 remap/fade table, matching pixmap.fade_tables.
    GpuTextureDesc fade_table_desc;
    fade_table_desc.width = 256;
    fade_table_desc.height = 64;
    fade_table_desc.format = GpuTextureFormat::R8;
    fade_table_desc.min_filter = GpuTextureFilter::Nearest;
    fade_table_desc.mag_filter = GpuTextureFilter::Nearest;
    fade_table_desc.initial_pixels.assign(pixmap.fade_tables, pixmap.fade_tables + (256 * 64));
    fade_table_desc.debug_name = "fade_table";
    m_impl->fade_table_tex_handle = m_impl->resource_mapper.RequestCreateTexture(fade_table_desc);
    if (m_impl->resource_mapper.ResolveTexture(m_impl->fade_table_tex_handle) == nullptr)
    {
        GLERR("Could not create the fade table texture. Switching to software.");
        fail_init("a required texture could not be created");
        return;
    }

    if (!m_impl->palette_index_lookup.Init(&m_impl->resource_mapper))
    {
        GLERR("Could not create the palette lookup texture. Switching to software.");
        fail_init("a required texture could not be created");
        return;
    }

    m_impl->ui.SetAtlas(&m_impl->atlas);
    m_impl->ui.SetPaletteTexture(m_impl->palette_tex_handle);
    m_impl->ui.SetFadeTableTexture(m_impl->fade_table_tex_handle);
    m_impl->ui.SetScreenSize((int)RendererPhysicalWidth(), (int)lbDisplay.PhysicalScreenHeight);
    m_impl->text.SetUIRenderer(&m_impl->ui);
    m_impl->cursor.SetUIRenderer(&m_impl->ui);
    m_impl->cursor.SetWorldRenderer(&m_impl->world);


    m_impl->world_atlas.SetResourceMapper(&m_impl->resource_mapper);
    if (!m_impl->world_atlas.CreateTexture())
    {
        fail_init("a required texture could not be created");
        return;
    }
    m_impl->world.SetAtlas(&m_impl->world_atlas);
    m_impl->world.SetResourceMapper(&m_impl->resource_mapper);
    m_impl->world.SetFadeTexture(m_impl->fade_table_tex_handle);
    m_impl->world.SetPaletteTexture(m_impl->palette_tex_handle);
    m_impl->world.SetPaletteIndexTexture(m_impl->palette_index_lookup.GetTexture());
    m_impl->world.SetScreenSize((int)RendererPhysicalWidth(), (int)lbDisplay.PhysicalScreenHeight);
    int32_t kspr_budget_layers = 128;
#ifndef NDEBUG
    if (GLStartupOptions_Get().caps_low)
        kspr_budget_layers = 4;
#endif
    m_impl->world.SetKeeperSpriteCacheLimits(caps.max_array_layers, kspr_budget_layers);
    bool force_shader_fail = false;
#ifndef NDEBUG
    force_shader_fail = GLStartupOptions_Get().fail == GLFailStage::Shader;
    if (force_shader_fail)
        GLERR("World shader build forced to fail by -glfail shader.");
#endif
    if (force_shader_fail || !m_impl->world.CompileShaders())
    {
        GLERR("A required world shader failed to build. Switching to software.");
        fail_init("a required shader could not be built");
        return;
    }

    m_impl->mapfade.SetResourceMapper(&m_impl->resource_mapper);
    m_impl->mapfade.SetPaletteTexture(m_impl->palette_tex_handle);
    m_impl->mapfade.SetFadeTableTexture(m_impl->fade_table_tex_handle);
    m_impl->mapfade.SetPaletteIndexTexture(m_impl->palette_index_lookup.GetTexture());
    if (!m_impl->mapfade.CompileShaders())
    {
        WARNLOG("RendererOpenGL::Init: parchment transition shaders unavailable -- transition disabled");
    }

    m_impl->imgpresent.SetResourceMapper(&m_impl->resource_mapper);
    m_impl->imgpresent.SetPaletteTexture(m_impl->palette_tex_handle);
    if (!m_impl->imgpresent.CompileShaders())
    {
        WARNLOG("RendererOpenGL::Init: raw image present shaders unavailable -- FMV/splash/backgrounds will not be drawn");
    }

    m_impl->zoomboxtiles.SetResourceMapper(&m_impl->resource_mapper);
    m_impl->zoomboxtiles.SetPaletteTexture(m_impl->palette_tex_handle);
    m_impl->zoomboxtiles.SetTileAtlas(&m_impl->world_atlas);
    if (!m_impl->zoomboxtiles.CompileShaders())
    {
        WARNLOG("RendererOpenGL::Init: zoom-box tile shaders unavailable -- zoom box terrain will not be drawn");
    }

    for (GLFrameData& fd : m_impl->frames)
    {
        fd.ui_cmds.shared_seq   = &fd.frame_seq;
        fd.text_cmds.shared_seq = &fd.frame_seq;
        fd.parchment_ui_cmds.shared_seq   = &fd.frame_seq;
        fd.parchment_text_cmds.shared_seq = &fd.frame_seq;
        fd.tooltip_ui_cmds.shared_seq   = &fd.frame_seq;
        fd.tooltip_text_cmds.shared_seq = &fd.frame_seq;
    }
    m_impl->ui.SetUICommandBuffers(&m_impl->frames[0].ui_cmds);
    m_impl->text.SetTextCommandBuffers(&m_impl->frames[0].text_cmds);
    m_impl->world.SetWorldCommandBuffers(&m_impl->frames[0].world_cmds);
    m_impl->write_idx = 0;

    glClearColor(0.06f, 0.06f, 0.10f, 1.0f);
    m_impl->init_ok = true;
}

void RendererOpenGL::render_thread_work()
{
    KFX_ZONE_COLOR("RendererOpenGL::render_thread_work", KFX_COLOR_RENDER_GPU);
    KFX_GPU_ZONE("GL Frame");

    GLFrameData& fd = m_impl->frames[m_impl->render_idx];

    {
        KFX_ZONE_COLOR("RendererOpenGL::FrameHousekeeping", KFX_COLOR_RENDER_GPU);
        m_impl->resource_mapper.ProcessDeferredDestroys(fd.sealed_frame_number);

        if (fd.palette_dirty)
        {
            fd.palette_dirty = false;
            const GLTexture* const tex = m_impl->resource_mapper.ResolveTexture(m_impl->palette_tex_handle);
            if (tex != nullptr)
            {
                glBindTexture(GL_TEXTURE_2D, tex->id);
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGBA, GL_UNSIGNED_BYTE, fd.palette_rgba);
                glBindTexture(GL_TEXTURE_2D, 0);
            }
            m_impl->palette_index_lookup.SetPalette(fd.palette_rgba);
        }

        m_impl->ui.SetFramePalette(fd.palette_rgba);

        m_impl->atlas.FlushPendingGL();

        if (!m_impl->world_atlas.IsInitialized() && block_ptrs[0] != nullptr)
            m_impl->world_atlas.Init();
        else
            m_impl->world_atlas.RebuildChanged();

        if (!m_impl->fade_tables_refreshed && fade_tables_ready)
        {
            m_impl->world.RefreshFadeTableAndSettings();
            m_impl->palette_index_lookup.RefreshBase(engine_palette);
            m_impl->palette_index_lookup.SetPalette(fd.palette_rgba);
            m_impl->fade_tables_refreshed = true;
        }
    }

    RenderGraph::Execute(*this);

    {
        KFX_ZONE_COLOR("RendererOpenGL::PresentScreenTarget", KFX_COLOR_RENDER_GPU);
        m_impl->PresentScreenTarget(fd);
    }

    // Not +1: a blocking palette fade draws this same frame again, so it is only
    // done once a newer one has been drawn.
    m_impl->completed_frames.store(fd.sealed_frame_number, std::memory_order_release);
}

static int GLErrorSlot(GLenum err)
{
    switch (err)
    {
        case GL_INVALID_ENUM:                  return 0;
        case GL_INVALID_VALUE:                 return 1;
        case GL_INVALID_OPERATION:             return 2;
        case GL_INVALID_FRAMEBUFFER_OPERATION: return 3;
        case GL_OUT_OF_MEMORY:                 return 4;
        case GL_STACK_UNDERFLOW:               return 5;
        case GL_STACK_OVERFLOW:                return 6;
        default:                               return 7;
    }
}

// Catches errors on drivers without KHR_debug, where nothing else would report them.
void RendererOpenGL::report_frame_gl_errors()
{
    for (int i = 0; i < 16; ++i)
    {
        const GLenum err = glGetError();
        if (err == GL_NO_ERROR)
            return;
        const uint8_t bit = (uint8_t)(1u << GLErrorSlot(err));
        if (m_impl->reported_gl_errors & bit)
            continue;
        m_impl->reported_gl_errors |= bit;
        GLERR("A graphics call failed during frame %llu: %s (0x%04x). Logged once per error type.",
              (unsigned long long)m_impl->completed_frames.load(std::memory_order_relaxed),
              GLErrorName(err), (unsigned)err);
    }
}

void RendererOpenGL::render_thread_present()
{
    const int want_interval = vsync_enabled ? 1 : 0;
    if (want_interval != m_impl->swap_interval)
    {
        m_gl_context->SetSwapInterval(want_interval);
        m_impl->swap_interval = want_interval;
    }
    {
        // blocks on vsync
        KFX_ZONE_COLOR("RendererOpenGL::SwapBuffers", KFX_COLOR_RENDER_GPU);
#if defined(__APPLE__)
        // macOS presents the default framebuffer only if it is the one bound
        // when the buffers are swapped; the frame is otherwise left in an
        // offscreen target and the window stays black.
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
#endif
        m_gl_context->SwapBuffers();
    }
    if (m_impl->check_gl_errors)
        report_frame_gl_errors();
    KFX_GPU_COLLECT();
    KFX_FRAMEMARK();
}

static FGPassResult ui_result(GLUIRenderer& ui)
{
    return ui.TakeDroppedRuns() ? FGPassResult::Failed : FGPassResult::Drawn;
}

FGPassResult RendererOpenGL::FGClearFrame()
{
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];

    m_impl->world.SetScreenSize(fd.screen_w, fd.screen_h);
    m_impl->ui.SetScreenSize(fd.screen_w, fd.screen_h);

    m_impl->BindScreenTarget(fd);
    glViewport(0, 0, fd.screen_w, fd.screen_h);
    GLfloat clear_rgba[4];
    frame_clear_colour(fd, clear_rgba);
    glClearColor(clear_rgba[0], clear_rgba[1], clear_rgba[2], clear_rgba[3]);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    m_impl->ui.BuildQuadsFromIR(fd.ui_cmds);
    m_impl->ui.TakeDroppedRuns(); // a drop belongs to the pass that drew it
    return FGPassResult::Drawn;
}

FGPassResult RendererOpenGL::FGBeginWorldCapture()
{
    GLfloat clear_rgba[4];
    frame_clear_colour(m_impl->frames[m_impl->render_idx], clear_rgba);
    const FGPassResult result = m_impl->world.BeginLensCapture(clear_rgba);
    m_impl->fg_lens_captured = (result == FGPassResult::Drawn);
    return result;
}

FGPassResult RendererOpenGL::FGExecuteWorld()
{
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    m_impl->world.GPURenderNow(fd.world_cmds);
    return FGPassResult::Drawn;
}

FGPassResult RendererOpenGL::FGFlushSwipeOverlay()
{
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    static const TextCommandBuffers s_no_text; // swipe never submits text
    m_impl->ui.DrawFromIR(fd.swipe_cmds, s_no_text, nullptr);
    return ui_result(m_impl->ui);
}

FGPassResult RendererOpenGL::FGResolveWorldCapture()
{
    if (!m_impl->fg_lens_captured)
        return FGPassResult::Skipped;
    m_impl->world.ResolveLensComposite();
    return FGPassResult::Drawn;
}

FGPassResult RendererOpenGL::FGCaptureMapFadeWorld()
{
    if (!m_impl->mapfade.IsCapturePendingRT())
        return FGPassResult::Skipped;
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    const bool captured = m_impl->mapfade.CaptureWorldFrame(fd.screen_w, fd.screen_h);
    // The parchment draws that follow need a clean screen, as the parchment view has.
    glViewport(0, 0, fd.screen_w, fd.screen_h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return captured ? FGPassResult::Drawn : FGPassResult::Failed;
}

FGPassResult RendererOpenGL::FGResolveMapFade()
{
    if (!m_impl->mapfade.IsActiveRT())
        return FGPassResult::Skipped;
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    bool ok = true;
    if (m_impl->mapfade.IsCapturePendingRT())
    {
        m_impl->ui.DrawFromIR(fd.parchment_ui_cmds, fd.parchment_text_cmds, &m_impl->text);
        ok = !m_impl->ui.TakeDroppedRuns();
        ok = m_impl->mapfade.CaptureParchmentFrame(fd.screen_w, fd.screen_h) && ok;
    }
    ok = m_impl->mapfade.ResolveComposite(fd.screen_w, fd.screen_h) && ok;
    return ok ? FGPassResult::Drawn : FGPassResult::Failed;
}

FGPassResult RendererOpenGL::FGExecuteImagePresents()
{
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    return m_impl->imgpresent.Resolve(fd.screen_w, fd.screen_h);
}

FGPassResult RendererOpenGL::FGExecuteImagePresentOverlay()
{
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    return m_impl->imgpresent.ResolveOverlay(fd.screen_w, fd.screen_h);
}

FGPassResult RendererOpenGL::FGDrawZoomBoxes()
{
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    return m_impl->zoomboxtiles.Resolve(fd.screen_w, fd.screen_h);
}

FGPassResult RendererOpenGL::FGDrawWorldSpriteLayer()
{
    m_impl->ui.DrawWorldSpriteLayerRT();
    return ui_result(m_impl->ui);
}

FGPassResult RendererOpenGL::FGDrawWorldOverlayFlatLayer()
{
    m_impl->ui.DrawWorldOverlayFlatLayerRT();
    return ui_result(m_impl->ui);
}

FGPassResult RendererOpenGL::FGDrawGameUI()
{
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    m_impl->ui.DrawGameUILayerRT(fd.text_cmds, &m_impl->text);
    return ui_result(m_impl->ui);
}

FGPassResult RendererOpenGL::FGDrawFrontOverlay()
{
    m_impl->ui.DrawFrontOverlay();
    return ui_result(m_impl->ui);
}

bool RendererOpenGL::ScheduleScreenshot(const char* path, int fmt)
{
    if (!path || (fmt != 1 && fmt != 2))
        return false;
    m_impl->screenshot_path = path;
    m_impl->screenshot_fmt  = fmt;
    return true;
}

FGPassResult RendererOpenGL::FGCaptureScreenshot()
{
    if (m_impl->screenshot_path.empty())
        return FGPassResult::Skipped;

    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    const int w = fd.screen_w;
    const int h = fd.screen_h;
    if (w <= 0 || h <= 0)
    {
        m_impl->screenshot_path.clear();
        return FGPassResult::Failed;
    }

    std::vector<unsigned char> pixels((size_t)w * (size_t)h * 4);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, m_impl->resource_mapper.GetScreenFramebuffer());
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    // GL's origin is bottom-left; flip rows for a top-down image file.
    std::vector<unsigned char> flipped(pixels.size());
    const size_t row_bytes = (size_t)w * 4;
    for (int row = 0; row < h; ++row)
        std::memcpy(flipped.data() + (size_t)row * row_bytes,
                    pixels.data() + (size_t)(h - 1 - row) * row_bytes, row_bytes);

    SDL_Surface* surf = SDL_CreateSurfaceFrom(w, h, SDL_PIXELFORMAT_RGBA32,
                                              flipped.data(), (int)row_bytes);
    bool ok = false;
    if (surf != nullptr)
    {
        ok = (m_impl->screenshot_fmt == 1) ? IMG_SavePNG(surf, m_impl->screenshot_path.c_str())
                                                 : SDL_SaveBMP(surf, m_impl->screenshot_path.c_str());
        if (!ok)
            ERRORLOG("Screenshot save failed (%s): %s", m_impl->screenshot_path.c_str(), SDL_GetError());
        SDL_DestroySurface(surf);
    }
    m_impl->screenshot_path.clear();
    return ok ? FGPassResult::Drawn : FGPassResult::Failed;
}

FGPassResult RendererOpenGL::FGExecuteCursor()
{
    GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    m_impl->world.DrawCursorKeeperSprites();
    m_impl->ui.DrawFromIR(fd.tooltip_ui_cmds, fd.tooltip_text_cmds, &m_impl->text);
    const FGPassResult result = ui_result(m_impl->ui);
    m_impl->cursor.DrawSnapshot(fd.cursor_snapshot);
    return result;
}

// The one state every pass starts from. The framebuffer is left as it is: the
// world passes draw into the lens target between its begin and resolve.
void RendererOpenGL::FGBeginPass(FGPass /*pass*/)
{
    const GLFrameData& fd = m_impl->frames[m_impl->render_idx];
    glViewport(0, 0, fd.screen_w, fd.screen_h);
    glDisable(GL_BLEND);
    glBlendEquation(GL_FUNC_ADD);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);
    glDisable(GL_SCISSOR_TEST);
    glDisable(GL_CULL_FACE);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glUseProgram(0);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
}

void RendererOpenGL::FGPassFailed(FGPass pass)
{
    const uint32_t bit = 1u << (uint32_t)pass;
    if (m_impl->reported_failed_passes & bit)
        return;
    m_impl->reported_failed_passes |= bit;
    GLWARN("The %s pass could not draw part of frame %llu. Logged once for this pass.",
           RenderGraph::PassName(pass),
           (unsigned long long)m_impl->frames[m_impl->render_idx].sealed_frame_number);
}

void RendererOpenGL::render_thread_cleanup()
{
    if (m_impl->functions_loaded)
    {
        m_impl->world.LogMemorySummary();
        // Everything holding mapper handles goes first; the mapper frees every GL
        // object last and refuses any use after that.
        m_impl->zoomboxtiles.Shutdown();
        m_impl->imgpresent.Shutdown();
        m_impl->mapfade.Shutdown();
        m_impl->world.Shutdown();
        m_impl->world_atlas.Free();
        m_impl->ui.Shutdown();
        m_impl->atlas.Free();
        m_impl->palette_index_lookup.Shutdown();
        m_impl->resource_mapper.ShutdownAll();
    }
    m_gl_context.reset();
}

void RendererOpenGL::SetDisplayPalette(const unsigned char* rgb8)
{
    if (m_impl == nullptr || rgb8 == nullptr) return;

    GLFrameData& fd = m_impl->frames[m_impl->write_idx];
    for (int i = 0; i < 256; ++i) {
        fd.palette_rgba[i * 4 + 0] = rgb8[i * 3 + 0];
        fd.palette_rgba[i * 4 + 1] = rgb8[i * 3 + 1];
        fd.palette_rgba[i * 4 + 2] = rgb8[i * 3 + 2];
        fd.palette_rgba[i * 4 + 3] = 255;
    }
    fd.palette_dirty = true;
}

void RendererOpenGL::ClearScreen(unsigned char colour)
{
    if (m_impl == nullptr) return;
    m_impl->frames[m_impl->write_idx].clear_index = colour;
}

void RendererOpenGL::PresentFrame()
{
    if (!m_gl_context || m_impl == nullptr || !GetPlatform()->GetWindowSystem()->HasWindow())
        return;

    RenderTaskProducerRegistry_ProduceAll(RendererFrameCounter_Current());

    m_impl->thread_mgr.WaitForCompletion();

    if (RendererIsFadeCachePreserved() && !RendererConsumeForceUIFlip())
    {
        // Blocking palette fade in progress: the game thread isn't running its
        // normal submit pass, so a real flip here would advance render_idx to
        // a buffer nothing was freshly drawn into (black screen). Keep
        // re-reading the last real frame and only refresh the palette
        // driving it.
        GLFrameData& write_fd  = m_impl->frames[m_impl->write_idx];
        GLFrameData& render_fd = m_impl->frames[m_impl->render_idx];
        if (write_fd.palette_dirty)
        {
            std::memcpy(render_fd.palette_rgba, write_fd.palette_rgba, sizeof(render_fd.palette_rgba));
            render_fd.palette_dirty = true;
            write_fd.palette_dirty = false;
        }

        RendererFrameCounter_Advance();
        m_impl->thread_mgr.Signal();
        return;
    }

    const int filled = m_impl->write_idx;  // this frame's IR, fully submitted by now
    const int next    = 1 - filled;        // safe to reuse for the NEXT frame

    GLFrameData& next_fd = m_impl->frames[next];
    next_fd.ui_cmds.Reset();
    next_fd.text_cmds.Reset();
    next_fd.world_cmds.Reset();
    next_fd.parchment_ui_cmds.Reset();
    next_fd.parchment_text_cmds.Reset();
    next_fd.swipe_cmds.Reset();
    next_fd.tooltip_ui_cmds.Reset();
    next_fd.tooltip_text_cmds.Reset();
    next_fd.frame_seq = 0;
    next_fd.palette_dirty = false; // defensive; a real change always re-sets this itself
    // Both slots must hold the current palette, not the one last written into them.
    std::memcpy(next_fd.palette_rgba, m_impl->frames[filled].palette_rgba, sizeof(next_fd.palette_rgba));
    next_fd.clear_index = m_impl->frames[filled].clear_index;

    
    m_impl->world.FlipBuffers();
    m_impl->mapfade.FlipBuffers();
    m_impl->imgpresent.FlipBuffers();
    m_impl->zoomboxtiles.FlipBuffers();

    m_impl->ui.SetUICommandBuffers(&next_fd.ui_cmds);
    m_impl->text.SetTextCommandBuffers(&next_fd.text_cmds);
    m_impl->world.SetWorldCommandBuffers(&next_fd.world_cmds);

    GLFrameData& filled_fd = m_impl->frames[filled];
    filled_fd.screen_w = (int32_t)RendererPhysicalWidth();
    filled_fd.screen_h = (int32_t)lbDisplay.PhysicalScreenHeight;
    m_impl->EnsureScreenTarget(filled_fd.screen_w, filled_fd.screen_h);
    filled_fd.screen_rt = m_impl->screen_rt_handle;
    {
        const IWindowSystem* ws = GetPlatform()->GetWindowSystem();
        int dw = 0, dh = 0, px = 0, py = 0, pw = 0, ph = 0;
        ws->GetDrawableSize(&dw, &dh);
        ws->GetPresentRect(&px, &py, &pw, &ph);
        filled_fd.drawable_w = dw;
        filled_fd.drawable_h = dh;
        filled_fd.present_x = px;
        filled_fd.present_y = py;
        filled_fd.present_w = pw;
        filled_fd.present_h = ph;
    }
    filled_fd.sealed_frame_number = RendererFrameCounter_Current();

    LbMouseOnBeginSwap();
    filled_fd.cursor_snapshot = m_impl->cursor.Snapshot();
    LbMouseOnEndSwap();

    m_impl->render_idx = filled;
    m_impl->write_idx  = next;

    RendererFrameCounter_Advance();

    m_impl->thread_mgr.Signal();
}

void RendererOpenGL::WaitIdle()
{
    if (m_impl != nullptr)
        m_impl->thread_mgr.WaitForCompletion();
}

uint64_t RendererOpenGL::CompletedFrame() const
{
    return m_impl != nullptr ? m_impl->completed_frames.load(std::memory_order_acquire) : 0;
}

bool RendererOpenGL::BeginFrame()
{
    return m_impl != nullptr && m_impl->init_ok;
}

bool RendererOpenGL::CanPresent() const
{
    return m_impl != nullptr && m_impl->thread_mgr.IsWorkDone();
}

void RendererOpenGL::EndFrame()
{
    // No-op: the real flip/signal work is PresentFrame() below, called
    // separately (unchanged) once a frame's submission is complete.
}

bool RendererOpenGL::PresentImage(const struct RendererPresentImageDesc* desc)
{
    if (m_impl == nullptr || !m_impl->imgpresent.IsReady())
        return false;
    m_impl->imgpresent.Submit(desc);
    return true;
}

void RendererOpenGL::PresentHugeSprite(const struct TbHugeSprite* spr, int32_t sp_len,
                                       int32_t x_shift, int32_t y_shift, int32_t units_per_px)
{
    if (m_impl == nullptr || !m_impl->imgpresent.IsReady())
        return;
    const int32_t w = RendererPhysicalWidth();
    const int32_t h = lbDisplay.PhysicalScreenHeight;
    if (w <= 0 || h <= 0)
        return;
    // The RLE never writes its transparent runs, so drawing into two buffers
    // pre-filled with different values and comparing them recovers per-pixel
    // opacity -- including opaque runs of palette index 0.
    const size_t npixels = (size_t)w * (size_t)h;
    std::vector<unsigned char>& pixels = m_impl->huge_sprite_pixels;
    std::vector<unsigned char>& coverage = m_impl->huge_sprite_coverage;
    pixels.assign(npixels, 0x00);
    coverage.assign(npixels, 0xFF);
    LbHugeSpriteDraw(spr, sp_len, pixels.data(), w, h, x_shift, y_shift, units_per_px);
    LbHugeSpriteDraw(spr, sp_len, coverage.data(), w, h, x_shift, y_shift, units_per_px);
    for (size_t i = 0; i < npixels; i++)
        coverage[i] = (pixels[i] == coverage[i]) ? 0xFF : 0x00;

    struct RendererPresentImageDesc desc = {};
    desc.dst_w = w;
    desc.dst_h = h;
    desc.src = pixels.data();
    desc.src_pitch = w;
    desc.src_w = w;
    desc.src_h = h;
    desc.kind = PRESENT_KIND_TRANSPARENT;
    desc.coverage = coverage.data();
    m_impl->imgpresent.Submit(&desc);
}

void RendererOpenGL::SubmitZoomBoxTiles(const uint16_t* tile_block_ids, int tiles_x, int tiles_y,
                                        int dst_x, int dst_y, int tile_w, int tile_h)
{
    if (m_impl == nullptr || !m_impl->zoomboxtiles.IsReady())
        return;
    m_impl->zoomboxtiles.Submit(tile_block_ids, tiles_x, tiles_y, dst_x, dst_y, tile_w, tile_h);
}

bool RendererOpenGL::SubmitLandviewZoom(const unsigned char* src_buf, int src_w, int src_h,
                                        float center_map_x, float center_map_y,
                                        float screen_cx,    float screen_cy,
                                        float scale)
{
    if (m_impl == nullptr || !m_impl->imgpresent.IsReady())
        return false;
    m_impl->imgpresent.SubmitZoom(src_buf, src_w, src_h, center_map_x, center_map_y,
                                  screen_cx, screen_cy, scale);
    return true;
}

class ITextRenderer* RendererOpenGL::GetTextRenderer()
{
    return m_impl ? &m_impl->text : nullptr;
}

class IUIRenderer* RendererOpenGL::GetUIRenderer()
{
    return m_impl ? &m_impl->ui : nullptr;
}

void RendererOpenGL::SubmitMapFadeStep(bool starting, float display_step, float warp_scale,
                                       const unsigned char* ghost_table)
{
    if (m_impl == nullptr) return;
    m_impl->mapfade.SubmitStep(starting, display_step, warp_scale, ghost_table);
}

void RendererOpenGL::EndMapFade()
{
    if (m_impl != nullptr)
        m_impl->mapfade.EndFade();
}

bool RendererOpenGL::MapFadeUnavailable() const
{
    return m_impl != nullptr && m_impl->mapfade.Unavailable();
}

void RendererOpenGL::BeginOverlayCapture(OverlayCaptureKind kind)
{
    if (m_impl == nullptr) return;
    GLFrameData& fd = m_impl->frames[m_impl->write_idx];
    switch (kind)
    {
    case OVERLAY_CAPTURE_PARCHMENT:
        m_impl->ui.SetUICommandBuffers(&fd.parchment_ui_cmds);
        m_impl->text.SetTextCommandBuffers(&fd.parchment_text_cmds);
        break;
    case OVERLAY_CAPTURE_SWIPE:
        // Text isn't redirected: the swipe overlay only ever submits sprites.
        m_impl->ui.SetUICommandBuffers(&fd.swipe_cmds);
        break;
    case OVERLAY_CAPTURE_TOOLTIP:
        m_impl->ui.SetUICommandBuffers(&fd.tooltip_ui_cmds);
        m_impl->text.SetTextCommandBuffers(&fd.tooltip_text_cmds);
        break;
    }
}

void RendererOpenGL::EndOverlayCapture(OverlayCaptureKind kind)
{
    if (m_impl == nullptr) return;
    GLFrameData& fd = m_impl->frames[m_impl->write_idx];
    m_impl->ui.SetUICommandBuffers(&fd.ui_cmds);
    if (kind == OVERLAY_CAPTURE_PARCHMENT || kind == OVERLAY_CAPTURE_TOOLTIP)
        m_impl->text.SetTextCommandBuffers(&fd.text_cmds);
}

bool RendererOpenGL::MapFadeSupportsNativeResolution() const
{
    return (m_impl != nullptr) && m_impl->mapfade.IsReady();
}

class ICursorLayer* RendererOpenGL::GetCursorLayer()
{
    return m_impl ? &m_impl->cursor : nullptr;
}

class IWorldViewRenderer* RendererOpenGL::GetWorldViewRenderer()
{
    return m_impl ? &m_impl->world : nullptr;
}
