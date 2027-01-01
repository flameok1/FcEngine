#include "Dx12Renderer.h"
#include "../RendererFactory.h"

namespace FcEngine::Rendering
{
    std::unique_ptr<IRenderer> CreateRenderer()
    {
        return std::make_unique<Dx12::Dx12Renderer>();
    }
}
