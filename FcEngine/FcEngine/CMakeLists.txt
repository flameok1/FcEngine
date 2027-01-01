# CMakeList.txt: FcEngine 的 CMake 專案，在此包含來源及定義
# 專案專屬邏輯。
#

# 將來源新增到此專案的可執行檔。
add_executable (FcEngine
  WIN32
  "FcEngine.cpp"
  "FcEngine.h"
  "FWin/FWin32App.cpp"
  "FWin/FWin32App.h"
  "Dx/DxCoreBase.cpp"
  "Dx/DxCoreBase.h"
  "Dx/Dx12Core.cpp"
  "Dx/Dx12Core.h"
  "Dx/Scene.cpp"
  "Dx/Scene.h"
)
target_link_libraries(FcEngine PRIVATE
  Microsoft::DirectX-Headers
  d3d12
  dxgi
  d3dcompiler
  dxguid
)

if (CMAKE_VERSION VERSION_GREATER 3.12)
  set_property(TARGET FcEngine PROPERTY CXX_STANDARD 20)
endif()

# TODO: 新增測試，並視需要安裝目標。
