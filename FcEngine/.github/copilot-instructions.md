# Project Context
- Platform: Windows 11, C++20, DirectX 12 (or 11)
- Build System: CMake, Windows SDK

# Coding Guidelines
- Always use `Microsoft::WRL::ComPtr` for DirectX COM objects; never use raw pointers for resource ownership.
- Wrap DirectX API calls returning `HRESULT` with the project's `ThrowIfFailed()` macro.
- Use `DirectXMath` (`XMFLOAT3`, `XMMATRIX`) for math operations and follow row-major/column-major conventions used in existing shaders.
- For HLSL shaders, match the root signature / constant buffer layout defined in `Shaders/Common.hlsl`.
- Keep changes minimal and strictly scoped to the requested code block or function.