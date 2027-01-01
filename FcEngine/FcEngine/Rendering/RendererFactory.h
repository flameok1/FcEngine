#pragma once

#include "IRenderer.h"
#include <memory>

namespace FcEngine::Rendering
{
    // The platform build supplies the concrete renderer implementation.
    std::unique_ptr<IRenderer> CreateRenderer();
}
