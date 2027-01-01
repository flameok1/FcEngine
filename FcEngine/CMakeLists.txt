# CMakeList.txt: 最上層的 CMake 專案檔，執行全域設定
# 並在這裡包含子專案。
#
cmake_minimum_required (VERSION 3.14)

# 如果支援，則為 MSVC 編譯器啟用熱重新載入。
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project ("FcEngine")

include(FetchContent)
FetchContent_Declare(
  DirectX-Headers
  GIT_REPOSITORY https://github.com/microsoft/DirectX-Headers.git
  GIT_TAG v1.614.1
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(DirectX-Headers)

FetchContent_Declare(
  imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG docking
  GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)

add_library(imgui SHARED
  "${imgui_SOURCE_DIR}/imgui.cpp"
  "${imgui_SOURCE_DIR}/imgui_demo.cpp"
  "${imgui_SOURCE_DIR}/imgui_draw.cpp"
  "${imgui_SOURCE_DIR}/imgui_tables.cpp"
  "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp"
  "${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp"
)
target_include_directories(imgui PUBLIC
  "${imgui_SOURCE_DIR}"
  "${imgui_SOURCE_DIR}/backends"
)
target_compile_definitions(imgui
  PRIVATE "IMGUI_API=__declspec(dllexport)"
  INTERFACE "IMGUI_API=__declspec(dllimport)"
)
target_link_libraries(imgui PRIVATE d3d12 dxgi d3dcompiler)
target_compile_features(imgui PRIVATE cxx_std_20)

# Locate DXC (DirectX Shader Compiler) from Windows SDK for Shader Model 6.x / DXR (lib_6_3+)
file(GLOB _WIN_SDK_BIN_DIRS "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64")
list(SORT _WIN_SDK_BIN_DIRS COMPARE NATURAL ORDER DESCENDING)
find_program(DXC_EXECUTABLE
  NAMES dxc.exe
  HINTS ${_WIN_SDK_BIN_DIRS}
  DOC "DirectX Shader Compiler (dxc.exe)"
)
if (NOT DXC_EXECUTABLE)
  message(WARNING "dxc.exe not found in Windows SDK; DXR shader compilation will be unavailable.")
else()
  message(STATUS "Found DXC: ${DXC_EXECUTABLE}")
endif()

# Helper function to compile HLSL shaders to DXIL using DXC (e.g., lib_6_3 for DXR)
function(fc_compile_dxil_shader TARGET_NAME HLSL_FILE OUTPUT_NAME PROFILE)
  if (NOT DXC_EXECUTABLE)
    message(FATAL_ERROR "Cannot compile ${HLSL_FILE}: dxc.exe not found.")
  endif()
  set(OUTPUT_PATH "${CMAKE_BINARY_DIR}/bin/${OUTPUT_NAME}")
  add_custom_command(
    OUTPUT "${OUTPUT_PATH}"
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/bin"
    COMMAND "${DXC_EXECUTABLE}" -T "${PROFILE}" -Fo "${OUTPUT_PATH}" "${HLSL_FILE}"
    DEPENDS "${HLSL_FILE}"
    COMMENT "Compiling DXIL shader (${PROFILE}): ${OUTPUT_NAME}"
    VERBATIM
  )
  target_sources(${TARGET_NAME} PRIVATE "${OUTPUT_PATH}")
endfunction()

# Include the engine library and its editor application.
add_subdirectory ("FcEngine")
add_subdirectory ("FcEditor")

set_target_properties(FcEngine FcEditor imgui PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
