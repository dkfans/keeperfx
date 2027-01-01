/******************************************************************************/
// Dungeon Keeper - Renderer Abstraction Layer
/******************************************************************************/
/** @file GLMapFadePass.cpp
 *     See GLMapFadePass.h for the design rationale.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "kfx/renderer/opengl/passes/GLMapFadePass.h"
#include "kfx/renderer/opengl/shaders/PassShaders.h"
#include "kfx/renderer/opengl/core/GLResourceMapper.h"
#include "kfx/renderer/opengl/core/GLLog.h"
#include "kfx/renderer/RendererThread.h"   // ASSERT_GAME_THREAD/ASSERT_RENDER_THREAD
#include "kfx/renderer/RendererManager.h"  // RendererPhysicalWidth
#include "bflib_basics.h"                  // ERRORLOG
#include "bflib_video.h"                   // lbDisplay
#include "kfx/profiling/KfxProfiling.h"
#include "post_inc.h"

/******************************************************************************/

GLMapFadePass::~GLMapFadePass() { }

bool GLMapFadePass::CompileShaders()
{
    if (m_resource_mapper == nullptr)
    {
        ERRORLOG("GLMapFadePass::CompileShaders -- no resource mapper set");
        return false;
    }

    if (!init_quad())
        return false;

    GpuProgramDesc desc;
    desc.vertex_src = LENS_COMPOSITE_VERTEX_SHADER;
    desc.fragment_src = MAPFADE_FRAGMENT_SHADER;
    desc.debug_name = "mapfade_composite";
    m_shader_handle = m_resource_mapper->RequestCreateProgram(desc);

    const GLProgram* prog = m_resource_mapper->ResolveProgram(m_shader_handle);
    if (!prog)
        return false;

    glUseProgram(prog->id);
    glUniform1i(glGetUniformLocation(prog->id, "u_parchment"), 0);
    glUniform1i(glGetUniformLocation(prog->id, "u_world"), 1);
    glUniform1i(glGetUniformLocation(prog->id, "u_palette"), 2);
    glUniform1i(glGetUniformLocation(prog->id, "u_index_lookup"), 3);
    glUniform1i(glGetUniformLocation(prog->id, "u_fade_table"), 4);
    glUniform1i(glGetUniformLocation(prog->id, "u_ghost"), 5);
    m_loc_step = glGetUniformLocation(prog->id, "u_step");
    m_loc_warp_scale = glGetUniformLocation(prog->id, "u_warp_scale");
    glUseProgram(0);

    GpuTextureDesc ghost_desc;
    ghost_desc.width = 256;
    ghost_desc.height = 256;
    ghost_desc.format = GpuTextureFormat::R8;
    ghost_desc.min_filter = GpuTextureFilter::Nearest;
    ghost_desc.mag_filter = GpuTextureFilter::Nearest;
    ghost_desc.wrap = GpuTextureWrap::Clamp;
    ghost_desc.debug_name = "mapfade_ghost";
    m_ghost_tex_handle = m_resource_mapper->RequestCreateTexture(ghost_desc);
    return m_resource_mapper->ResolveTexture(m_ghost_tex_handle) != nullptr;
}

bool GLMapFadePass::init_quad()
{
    static const float k_quad[] = {
        //  x,     y,    u,    v
        -1.0f, -1.0f,  0.0f, 0.0f,
         1.0f, -1.0f,  1.0f, 0.0f,
         1.0f,  1.0f,  1.0f, 1.0f,
        -1.0f, -1.0f,  0.0f, 0.0f,
         1.0f,  1.0f,  1.0f, 1.0f,
        -1.0f,  1.0f,  0.0f, 1.0f,
    };

    GpuGeometryBufferDesc desc;
    desc.vertex_stride = 4 * (uint32_t)sizeof(float);
    desc.attribs = {
        { 0, 2, GpuVertexAttribType::Float, 0 },
        { 1, 2, GpuVertexAttribType::Float, 2 * (uint32_t)sizeof(float) },
    };
    desc.dynamic = false; // static unit quad, content never changes after this
    desc.initial_vertex_capacity = sizeof(k_quad);
    desc.debug_name = "mapfade_quad";
    m_quad_geom_handle = m_resource_mapper->RequestCreateGeometryBuffer(desc);

    const GLGeometryBuffer* geom = m_resource_mapper->ResolveGeometryBuffer(m_quad_geom_handle);
    if (!geom) return false;

    glBindBuffer(GL_ARRAY_BUFFER, geom->vbo);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(k_quad), k_quad);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    return true;
}

void GLMapFadePass::Shutdown()
{
    // The mapper's ShutdownAll(), which runs after this, frees the targets.
    m_parchment_rt_handle = kInvalidGpuResource;
    m_tex_world_handle = kInvalidGpuResource;
    m_capture_gt_w = m_capture_gt_h = 0;
    m_cmd = IRMapFadeCmd{};
    m_rt_cmd = IRMapFadeCmd{};
}

void GLMapFadePass::SubmitStep(bool starting, float display_step, float warp_scale, const unsigned char* ghost_table)
{
    ASSERT_GAME_THREAD();
    m_cmd.active = true;
    m_cmd.step = display_step;
    m_cmd.warp_scale = warp_scale;
    m_cmd.capture_pending = starting;
    if (starting)
        m_unavailable.store(false, std::memory_order_relaxed);
    if (m_cmd.capture_pending && ghost_table != nullptr)
        m_cmd.ghost_table.assign(ghost_table, ghost_table + 256 * 256);

    if (m_cmd.capture_pending)
        EnsureCaptureResources((int)RendererPhysicalWidth(), (int)lbDisplay.PhysicalScreenHeight);
}

void GLMapFadePass::FlipBuffers()
{
    ASSERT_GAME_THREAD();
    m_rt_cmd = std::move(m_cmd);
    m_cmd = IRMapFadeCmd{};
    // The game says when a fade ends; a flip without a step (a palette fade,
    // a forced UI flip) is not the end.
    if (m_end_requested && !m_rt_cmd.active)
    {
        release_capture_resources();
        m_end_requested = false;
    }
}

void GLMapFadePass::release_capture_resources()
{
    if (!m_resource_mapper)
        return;
    if (m_parchment_rt_handle != kInvalidGpuResource)
        m_resource_mapper->RequestRelease(m_parchment_rt_handle);
    if (m_tex_world_handle != kInvalidGpuResource)
        m_resource_mapper->RequestRelease(m_tex_world_handle);
    m_parchment_rt_handle = kInvalidGpuResource;
    m_tex_world_handle = kInvalidGpuResource;
    m_capture_gt_w = m_capture_gt_h = 0;
    m_fail_logged = false;
    m_unavailable.store(false, std::memory_order_relaxed);
}

void GLMapFadePass::EnsureCaptureResources(int w, int h)
{
    if (!m_resource_mapper || w <= 0 || h <= 0)
        return;
    if (m_parchment_rt_handle != kInvalidGpuResource && m_tex_world_handle != kInvalidGpuResource
        && m_capture_gt_w == w && m_capture_gt_h == h)
        return;

    GpuRenderTargetDesc rt_desc;
    rt_desc.width = w;
    rt_desc.height = h;
    rt_desc.attachments = { { GpuTextureFormat::RGBA8, false } };
    rt_desc.debug_name = "mapfade_parchment";
    rt_desc.screen_sized = true;

    GpuTextureDesc world_desc;
    world_desc.width = w;
    world_desc.height = h;
    world_desc.format = GpuTextureFormat::RGBA8;
    world_desc.min_filter = GpuTextureFilter::Linear;
    world_desc.mag_filter = GpuTextureFilter::Linear;
    world_desc.wrap = GpuTextureWrap::Clamp;
    world_desc.debug_name = "mapfade_world";
    world_desc.screen_sized = true;

    if (m_parchment_rt_handle == kInvalidGpuResource)
        m_parchment_rt_handle = m_resource_mapper->RequestCreateRenderTarget(rt_desc);
    else
        m_parchment_rt_handle = m_resource_mapper->RequestReloadRenderTarget(m_parchment_rt_handle, rt_desc);

    if (m_tex_world_handle == kInvalidGpuResource)
        m_tex_world_handle = m_resource_mapper->RequestCreateTexture(world_desc);
    else
        m_tex_world_handle = m_resource_mapper->RequestReloadTexture(m_tex_world_handle, world_desc);

    m_capture_gt_w = w;
    m_capture_gt_h = h;
}

bool GLMapFadePass::CaptureParchmentFrame(int w, int h)
{
    ASSERT_RENDER_THREAD();
    if (!m_resource_mapper || m_parchment_rt_handle == kInvalidGpuResource) return false;
    const GLRenderTarget* rt = m_resource_mapper->ResolveRenderTarget(m_parchment_rt_handle);
    if (!rt || w <= 0 || h <= 0) return false;

    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, rt->fbo);
    if (glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
    {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_resource_mapper->GetScreenFramebuffer());
        glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    else
    {
        ERRORLOG("GLMapFadePass: parchment FBO incomplete -- transition will show a blank parchment side this run");
        glBindFramebuffer(GL_FRAMEBUFFER, m_resource_mapper->GetScreenFramebuffer());
        return false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, m_resource_mapper->GetScreenFramebuffer());
    return true;
}

bool GLMapFadePass::CaptureWorldFrame(int w, int h)
{
    ASSERT_RENDER_THREAD();
    KFX_ZONE("GLMapFadePass::CaptureWorldFrame");
    if (!m_resource_mapper || m_tex_world_handle == kInvalidGpuResource) return false;
    const GLTexture* world_tex = m_resource_mapper->ResolveTexture(m_tex_world_handle);
    if (!world_tex || w <= 0 || h <= 0)
        return false;
        
    GLuint tmp_fbo = 0;
    glGenFramebuffers(1, &tmp_fbo);
    glBindFramebuffer(GL_DRAW_FRAMEBUFFER, tmp_fbo);
    glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, world_tex->id, 0);

    const bool complete = glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    if (complete)
    {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, m_resource_mapper->GetScreenFramebuffer());
        glBlitFramebuffer(0, 0, w, h, 0, 0, w, h, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    else
    {
        ERRORLOG("GLMapFadePass: world-capture FBO incomplete -- transition will show a blank world side this run");
    }

    glBindFramebuffer(GL_FRAMEBUFFER, m_resource_mapper->GetScreenFramebuffer());
    glDeleteFramebuffers(1, &tmp_fbo);
    return complete;
}

bool GLMapFadePass::ResolveComposite(int screen_w, int screen_h)
{
    ASSERT_RENDER_THREAD();
    if (!m_resource_mapper) return false;

    const GLTexture* ghost_tex = m_resource_mapper->ResolveTexture(m_ghost_tex_handle);
    if (ghost_tex != nullptr && m_rt_cmd.ghost_table.size() == 256u * 256u)
    {
        glBindTexture(GL_TEXTURE_2D, ghost_tex->id);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 256, GL_RED, GL_UNSIGNED_BYTE, m_rt_cmd.ghost_table.data());
        glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
        glBindTexture(GL_TEXTURE_2D, 0);
    }

    if (m_parchment_rt_handle == kInvalidGpuResource || m_tex_world_handle == kInvalidGpuResource)
        return false;
    const GLRenderTarget* parchment_rt = m_resource_mapper->ResolveRenderTarget(m_parchment_rt_handle);
    const GLTexture* world_tex = m_resource_mapper->ResolveTexture(m_tex_world_handle);
    if (!parchment_rt || parchment_rt->color_attachments.empty() || !world_tex)
    {
        // Only the capture frame draws the parchment, so ask the game to end the fade.
        m_unavailable.store(true, std::memory_order_relaxed);
        if (!m_fail_logged)
            GLWARN("Not enough video memory for the map transition; showing the map straight away.");
        m_fail_logged = true;
        return false;
    }

    const GLProgram* prog = m_resource_mapper->ResolveProgram(m_shader_handle);
    const GLGeometryBuffer* geom = m_resource_mapper->ResolveGeometryBuffer(m_quad_geom_handle);
    const GLTexture* palette_tex = m_resource_mapper->ResolveTexture(m_palette_tex_handle);
    const GLTexture* fade_tex = m_resource_mapper->ResolveTexture(m_fade_table_tex_handle);
    const GLTexture* index_tex = m_resource_mapper->ResolveTexture(m_palette_index_tex_handle);
    if (!prog || !geom || !ghost_tex || !palette_tex || !fade_tex || !index_tex)
        return false;

    glViewport(0, 0, screen_w, screen_h);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);

    glUseProgram(prog->id);
    glBindVertexArray(geom->vao);

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, parchment_rt->color_attachments[0]);
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, world_tex->id);
    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, palette_tex->id);
    glActiveTexture(GL_TEXTURE3);
    glBindTexture(GL_TEXTURE_2D, index_tex->id);
    glActiveTexture(GL_TEXTURE4);
    glBindTexture(GL_TEXTURE_2D, fade_tex->id);
    glActiveTexture(GL_TEXTURE5);
    glBindTexture(GL_TEXTURE_2D, ghost_tex->id);

    glUniform1f(m_loc_step, m_rt_cmd.step);
    glUniform1f(m_loc_warp_scale, m_rt_cmd.warp_scale);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    glUseProgram(0);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDepthMask(GL_TRUE);
    return true;
}
