#include "pre_inc.h"
#include "kfx/renderer/RenderGraph.h"
#include "kfx/renderer/IFrameGraphExecutor.h"
#include "kfx/profiling/KfxProfiling.h"
#include "post_inc.h"

static void Report(IFrameGraphExecutor& exec, FGPass pass, FGPassResult result)
{
    if (result == FGPassResult::Failed)
        exec.FGPassFailed(pass);
}

const char* RenderGraph::PassName(FGPass pass)
{
    switch (pass)
    {
    case FGPass::ClearFrame:                  return "frame clear";
    case FGPass::PopulateUI:                  return "interface setup";
    case FGPass::BeginWorldCapture:           return "lens effect capture";
    case FGPass::ExecuteWorld:                return "world";
    case FGPass::DrawWorldSpriteLayer:        return "creature status";
    case FGPass::DrawWorldOverlayFlatLayer:   return "room flag and floating text";
    case FGPass::FlushSwipeOverlay:           return "possession swipe";
    case FGPass::ResolveWorldCapture:         return "lens effect";
    case FGPass::ApplyLensPaletteUIExclusion: return "lens palette";
    case FGPass::CaptureMapFadeWorld:         return "map transition world capture";
    case FGPass::ExecuteImagePresents:        return "full-screen image";
    case FGPass::DrawOverheadMap:             return "overhead map";
    case FGPass::ExecutePiPCaptures:          return "picture-in-picture";
    case FGPass::DrawGameUI:                  return "game interface";
    case FGPass::ResolveMapFade:              return "map transition";
    case FGPass::DrawZoomBoxes:               return "zoom box";
    case FGPass::DrawFrontOverlay:            return "front overlay";
    case FGPass::ExecuteText:                 return "text";
    case FGPass::ExecuteImagePresentOverlay:  return "full-screen image overlay";
    case FGPass::ExecuteCursor:               return "cursor and tooltip";
    case FGPass::DrawDevToolsOverlay:         return "developer overlay";
    case FGPass::CaptureScreenshot:           return "screenshot";
    case FGPass::ApplyScrgbLift:              return "HDR lift";
    case FGPass::Count:                       break;
    }
    return "unknown";
}

// Ported verbatim (order + constraints) from develop's RenderGraph::Execute().
void RenderGraph::Execute(IFrameGraphExecutor& exec)
{
    KFX_ZONE_COLOR("RenderGraph::Execute", KFX_COLOR_RENDER_CPU);

    // This function OWNS the per-frame execution order. Each call
    // is one ordered phase realised by the backend.
    // Ordering constraints:
    //   - World, its sprite/flat overlay layers and the swipe must run INSIDE
    //     the lens FBO bracket (FGBeginWorldCapture ... FGResolveWorldCapture):
    //     software draws all of them into the lens buffer, so the lens
    //     distorts them together.
    //   - The map-fade world snapshot runs AFTER every world layer and BEFORE
    //     image-presents / overhead, which draw the parchment. Its parchment
    //     snapshot and composite run once the parchment is on screen.
    //   - Screenshot / scRGB-lift run last, after all draws, before the swap
    //     (which stays in the backend's EndFrame/present).

    // Frame setup.
    { KFX_ZONE_COLOR("FG::ClearFrame", KFX_COLOR_RENDER_CPU); exec.FGBeginPass(FGPass::ClearFrame); Report(exec, FGPass::ClearFrame, exec.FGClearFrame()); }
    { KFX_ZONE_COLOR("FG::PopulateUI", KFX_COLOR_RENDER_CPU); exec.FGBeginPass(FGPass::PopulateUI); Report(exec, FGPass::PopulateUI, exec.FGPopulateUI()); }

    // World, world-space sprite / flat overlay layers and swipe, inside the
    // lens scene-capture bracket.
    { KFX_ZONE_COLOR("FG::BeginWorldCapture", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::BeginWorldCapture); Report(exec, FGPass::BeginWorldCapture, exec.FGBeginWorldCapture()); }
    { KFX_ZONE_COLOR("FG::ExecuteWorld", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ExecuteWorld); Report(exec, FGPass::ExecuteWorld, exec.FGExecuteWorld()); }
    { KFX_ZONE_COLOR("FG::DrawWorldSpriteLayer", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::DrawWorldSpriteLayer); Report(exec, FGPass::DrawWorldSpriteLayer, exec.FGDrawWorldSpriteLayer()); }
    { KFX_ZONE_COLOR("FG::DrawWorldOverlayFlatLayer", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::DrawWorldOverlayFlatLayer); Report(exec, FGPass::DrawWorldOverlayFlatLayer, exec.FGDrawWorldOverlayFlatLayer()); }
    { KFX_ZONE_COLOR("FG::FlushSwipeOverlay", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::FlushSwipeOverlay); Report(exec, FGPass::FlushSwipeOverlay, exec.FGFlushSwipeOverlay()); }
    { KFX_ZONE_COLOR("FG::ResolveWorldCapture", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ResolveWorldCapture); Report(exec, FGPass::ResolveWorldCapture, exec.FGResolveWorldCapture()); }
    { KFX_ZONE_COLOR("FG::ApplyLensPaletteUIExclusion", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ApplyLensPaletteUIExclusion); Report(exec, FGPass::ApplyLensPaletteUIExclusion, exec.FGApplyLensPaletteUIExclusion()); }

    // Map-fade world snapshot (after world, before presents / overhead).
    { KFX_ZONE_COLOR("FG::CaptureMapFadeWorld", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::CaptureMapFadeWorld); Report(exec, FGPass::CaptureMapFadeWorld, exec.FGCaptureMapFadeWorld()); }

    // Full-screen image presents (backgrounds / parchment / FMV).
    { KFX_ZONE_COLOR("FG::ExecuteImagePresents", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ExecuteImagePresents); Report(exec, FGPass::ExecuteImagePresents, exec.FGExecuteImagePresents()); }

    // Overhead map / PiP captures.
    { KFX_ZONE_COLOR("FG::DrawOverheadMap", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::DrawOverheadMap); Report(exec, FGPass::DrawOverheadMap, exec.FGDrawOverheadMap()); }
    { KFX_ZONE_COLOR("FG::ExecutePiPCaptures", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ExecutePiPCaptures); Report(exec, FGPass::ExecutePiPCaptures, exec.FGExecutePiPCaptures()); }

    // Game UI, then the map-fade parchment snapshot and composite.
    { KFX_ZONE_COLOR("FG::DrawGameUI", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::DrawGameUI); Report(exec, FGPass::DrawGameUI, exec.FGDrawGameUI()); }
    { KFX_ZONE_COLOR("FG::ResolveMapFade", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ResolveMapFade); Report(exec, FGPass::ResolveMapFade, exec.FGResolveMapFade()); }

    // Zoom-box tiles (on top of GameUI), front overlay, text.
    { KFX_ZONE_COLOR("FG::DrawZoomBoxes", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::DrawZoomBoxes); Report(exec, FGPass::DrawZoomBoxes, exec.FGDrawZoomBoxes()); }
    { KFX_ZONE_COLOR("FG::DrawFrontOverlay", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::DrawFrontOverlay); Report(exec, FGPass::DrawFrontOverlay, exec.FGDrawFrontOverlay()); }
    { KFX_ZONE_COLOR("FG::ExecuteText", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ExecuteText); Report(exec, FGPass::ExecuteText, exec.FGExecuteText()); }

    // Image-present overlay (e.g. landview window frame) -- after Game UI
    // and text so it draws on top of them, matching the immediate-mode
    // renderer's call-order-determined layering.
    { KFX_ZONE_COLOR("FG::ExecuteImagePresentOverlay", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ExecuteImagePresentOverlay); Report(exec, FGPass::ExecuteImagePresentOverlay, exec.FGExecuteImagePresentOverlay()); }

    // Cursor, dev overlay.
    { KFX_ZONE_COLOR("FG::ExecuteCursor", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ExecuteCursor); Report(exec, FGPass::ExecuteCursor, exec.FGExecuteCursor()); }
    { KFX_ZONE_COLOR("FG::DrawDevToolsOverlay", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::DrawDevToolsOverlay); Report(exec, FGPass::DrawDevToolsOverlay, exec.FGDrawDevToolsOverlay()); }

    // Present-time captures (before the backend's buffer swap).
    { KFX_ZONE_COLOR("FG::CaptureScreenshot", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::CaptureScreenshot); Report(exec, FGPass::CaptureScreenshot, exec.FGCaptureScreenshot()); }
    { KFX_ZONE_COLOR("FG::ApplyScrgbLift", KFX_COLOR_RENDER_GPU); exec.FGBeginPass(FGPass::ApplyScrgbLift); Report(exec, FGPass::ApplyScrgbLift, exec.FGApplyScrgbLift()); }
}
