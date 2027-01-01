#ifndef RENDERER_RENDERGRAPH_H
#define RENDERER_RENDERGRAPH_H

#include <cstdint>

class IFrameGraphExecutor;
enum class FGPass : uint8_t;

// Canonical per-frame phase order, shared by every IFrameGraphExecutor
// implementation (RendererSoftware, RendererOpenGL, and any future backend).
class RenderGraph {
public:
    static void Execute(IFrameGraphExecutor& exec);
    /** Player-readable name of a pass, for log lines. */
    static const char* PassName(FGPass pass);
};

#endif // RENDERER_RENDERGRAPH_H
