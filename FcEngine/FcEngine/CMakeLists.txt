# FcEngine is the rendering/runtime library used by applications such as FcEditor.
add_library(FcEngine SHARED
  "FcEngine.cpp"
  "FcEngine.h"
  "InputState.h"
  "Core/Math.h"
  "Core/Camera.cpp"
  "Core/Camera.h"
  "Core/Model.cpp"
  "Core/Model.h"
  "Core/Scene.cpp"
  "Core/Scene.h"
  "FWin/FWin32App.cpp"
  "FWin/FWin32App.h"
  "Rendering/IRenderer.h"
  "Rendering/RendererFactory.h"
  "Rendering/RenderSettings.h"
  "Rendering/Dx/DxCoreBase.cpp"
  "Rendering/Dx/DxCoreBase.h"
  "Rendering/Dx/Dx12Renderer.cpp"
  "Rendering/Dx/Dx12Renderer.h"
  "Rendering/Dx/RendererFactory.cpp"
)

target_compile_definitions(FcEngine PRIVATE FCENGINE_EXPORTS)
target_include_directories(FcEngine PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(FcEngine PUBLIC
  imgui
  PRIVATE
  FcEditorUI
  Microsoft::DirectX-Headers
  d3d12
  dxgi
  d3dcompiler
  dxguid
)

fc_compile_dxil_shader(
  FcEngine
  "${CMAKE_CURRENT_SOURCE_DIR}/Rendering/Dx/raytracing.hlsl"
  "raytracing.dxil"
  "lib_6_3"
)

target_compile_features(FcEngine PRIVATE cxx_std_20)
