#ifndef RENDERER_IFRAMEGRAPHEXECUTOR_H
#define RENDERER_IFRAMEGRAPHEXECUTOR_H

#include <cstdint>

/** What one frame-graph pass did this frame. */
enum class FGPassResult : uint8_t {
    Skipped, ///< Nothing to draw this frame (e.g. no lens effect active).
    Drawn,   ///< Drew everything it was given.
    Failed,  ///< Had work but could not draw some or all of it.
};

/** Every phase RenderGraph::Execute() runs, in the order it runs them. */
enum class FGPass : uint8_t {
    ClearFrame,
    PopulateUI,
    BeginWorldCapture,
    ExecuteWorld,
    DrawWorldSpriteLayer,
    DrawWorldOverlayFlatLayer,
    FlushSwipeOverlay,
    ResolveWorldCapture,
    ApplyLensPaletteUIExclusion,
    CaptureMapFadeWorld,
    ExecuteImagePresents,
    DrawOverheadMap,
    ExecutePiPCaptures,
    DrawGameUI,
    ResolveMapFade,
    DrawZoomBoxes,
    DrawFrontOverlay,
    ExecuteText,
    ExecuteImagePresentOverlay,
    ExecuteCursor,
    DrawDevToolsOverlay,
    CaptureScreenshot,
    ApplyScrgbLift,
    Count,
};
static_assert((uint32_t)FGPass::Count <= 32, "backends keep one bit per pass");

// Ordered per-frame phase hooks. The call order is owned by RenderGraph::Execute().
// A hook a backend does not override has nothing to do, so it reports Skipped.
// Every pass starts from the state FGBeginPass() sets, never from what the last
// pass left, and sets anything else it needs itself.
class IFrameGraphExecutor {
public:
    virtual ~IFrameGraphExecutor() = default;

    // -- Frame setup ---------------------------------------------------------
    virtual FGPassResult FGClearFrame() { return FGPassResult::Skipped; }
    virtual FGPassResult FGPopulateUI() { return FGPassResult::Skipped; }

    // -- World inside the lens scene-capture bracket -------------------------
    virtual FGPassResult FGBeginWorldCapture() { return FGPassResult::Skipped; }
    virtual FGPassResult FGExecuteWorld() { return FGPassResult::Skipped; }
    virtual FGPassResult FGFlushSwipeOverlay() { return FGPassResult::Skipped; }
    virtual FGPassResult FGResolveWorldCapture() { return FGPassResult::Skipped; }
    virtual FGPassResult FGApplyLensPaletteUIExclusion() { return FGPassResult::Skipped; }

    // -- World-space sprite / flat overlay layers ----------------------------
    virtual FGPassResult FGDrawWorldSpriteLayer() { return FGPassResult::Skipped; }
    virtual FGPassResult FGDrawWorldOverlayFlatLayer() { return FGPassResult::Skipped; }

    // -- Map-fade world snapshot (after all world layers, before the parchment)
    virtual FGPassResult FGCaptureMapFadeWorld() { return FGPassResult::Skipped; }

    // -- Full-screen image presents (backgrounds / parchment / FMV) ---------
    virtual FGPassResult FGExecuteImagePresents() { return FGPassResult::Skipped; }

    // -- Overhead map / PiP / zoom box ---------------------------------------
    virtual FGPassResult FGDrawOverheadMap() { return FGPassResult::Skipped; }
    virtual FGPassResult FGExecutePiPCaptures() { return FGPassResult::Skipped; }

    // -- Game UI, then the map-fade parchment snapshot and composite --------
    virtual FGPassResult FGDrawGameUI() { return FGPassResult::Skipped; }
    virtual FGPassResult FGResolveMapFade() { return FGPassResult::Skipped; }

    // -- Zoom-box tiles (on top of GameUI), front overlay, text -------------
    virtual FGPassResult FGDrawZoomBoxes() { return FGPassResult::Skipped; }
    virtual FGPassResult FGDrawFrontOverlay() { return FGPassResult::Skipped; }
    virtual FGPassResult FGExecuteText() { return FGPassResult::Skipped; }

    // -- Full-screen image-present overlay (e.g. landview window frame) --
    // -- runs after Game UI/text so it draws on top of them, unlike the
    // -- early background present in FGExecuteImagePresents() above. -----
    virtual FGPassResult FGExecuteImagePresentOverlay() { return FGPassResult::Skipped; }

    // -- Cursor, dev overlay -------------------------------------------------
    virtual FGPassResult FGExecuteCursor() { return FGPassResult::Skipped; }
    virtual FGPassResult FGDrawDevToolsOverlay() { return FGPassResult::Skipped; }

    // -- Present-time captures ------------------------------------------------
    virtual FGPassResult FGCaptureScreenshot() { return FGPassResult::Skipped; }
    virtual FGPassResult FGApplyScrgbLift() { return FGPassResult::Skipped; }

    /** Called by RenderGraph::Execute() before every pass. */
    virtual void FGBeginPass(FGPass /*pass*/) {}

    /** Called by RenderGraph::Execute() each time a pass returns Failed. */
    virtual void FGPassFailed(FGPass /*pass*/) {}
};

#endif // RENDERER_IFRAMEGRAPHEXECUTOR_H
