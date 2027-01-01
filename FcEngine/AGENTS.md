# Project Context
- Platforms: Windows 11 and macOS, C++20; DirectX 12 on Windows and Metal on macOS.
- Build System: CMake, Windows SDK

# Architecture
- Maintain one shared copy of engine and project data. Do not duplicate scene, game-object, camera, render-settings, or mesh-generation data in platform-specific code.
- Put shared data and behavior in the common `FcEngine/Core` and `FcEngine/Rendering` layers. All platform code must read and update this data through those shared layers; platform backends must not keep separate authoritative copies.
- At startup, select and initialize the backend for the current platform (DirectX 12 on Windows, Metal on macOS). Route rendering through `FcEngine::Rendering::IRenderer`; platform code must not bypass this interface.
- Each platform backend is responsible for supporting the shared rendering interface and presenting the shared scene data with its native graphics API. Keep platform-specific implementation in renderer backends and native window/input integration.
- Use the same shared scene and mesh data and preserve the same edit/play behavior on every platform.

# Coding Guidelines
- Always use `Microsoft::WRL::ComPtr` for DirectX COM objects; never use raw pointers for resource ownership.
- Wrap DirectX API calls returning `HRESULT` with the project's `ThrowIfFailed()` macro.
- Use `DirectXMath` (`XMFLOAT3`, `XMMATRIX`) for math operations and follow row-major/column-major conventions used in existing shaders.
- Keep changes minimal and strictly scoped to the requested code block or function.
