# FcEngine is the rendering/runtime library used by applications such as FcEditor.
add_library(FcEngine SHARED
  "FcEngine.cpp"
  "FcEngine.h"
  "InputState.h"
  "Math/Math.h"
  "FWin/FWin32App.cpp"
  "FWin/FWin32App.h"
  "Dx/Camera.cpp"
  "Dx/Camera.h"
  "Dx/DxCoreBase.cpp"
  "Dx/DxCoreBase.h"
  "Dx/Dx12Core.cpp"
  "Dx/Dx12Core.h"
  "Dx/IRenderBackend.h"
  "Dx/Model.cpp"
  "Dx/Model.h"
  "Dx/RenderSettings.h"
  "Dx/Scene.cpp"
  "Dx/Scene.h"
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
  "${CMAKE_CURRENT_SOURCE_DIR}/Dx/raytracing.hlsl"
  "raytracing.dxil"
  "lib_6_3"
)

target_compile_features(FcEngine PRIVATE cxx_std_20)
