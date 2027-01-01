# Project Context
- Platforms: Windows 11 and macOS, C++20; DirectX 12 on Windows and Metal on macOS.
- Build System: CMake, Windows SDK

# Architecture
- Route all platform rendering through `FcEngine::Rendering::IRenderer`; platform code belongs in renderer backends and must not bypass the interface.
- Keep scene, game-object, camera, render-settings, and mesh-generation data in the shared `FcEngine/Core` and `FcEngine/Rendering` layers.
- Keep platform differences limited to renderer/backend implementation and native window/input integration. Use the same scene and mesh data and preserve the same edit/play behavior on every platform.

# Coding Guidelines
- Always use `Microsoft::WRL::ComPtr` for DirectX COM objects; never use raw pointers for resource ownership.
- Wrap DirectX API calls returning `HRESULT` with the project's `ThrowIfFailed()` macro.
- Use `DirectXMath` (`XMFLOAT3`, `XMMATRIX`) for math operations and follow row-major/column-major conventions used in existing shaders.
- Keep changes minimal and strictly scoped to the requested code block or function.
