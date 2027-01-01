# CMakeList.txt: 最上層的 CMake 專案檔，執行全域設定
# 並在這裡包含子專案。
#
cmake_minimum_required (VERSION 3.20)

# 如果支援，則為 MSVC 編譯器啟用熱重新載入。
if (POLICY CMP0141)
  cmake_policy(SET CMP0141 NEW)
  set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<IF:$<AND:$<C_COMPILER_ID:MSVC>,$<CXX_COMPILER_ID:MSVC>>,$<$<CONFIG:Debug,RelWithDebInfo>:EditAndContinue>,$<$<CONFIG:Debug,RelWithDebInfo>:ProgramDatabase>>")
endif()

project ("FcEngine" LANGUAGES CXX)

if(APPLE)
  enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)
FetchContent_Declare(
  imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG docking
  GIT_SHALLOW TRUE
  UPDATE_DISCONNECTED TRUE
  SOURCE_SUBDIR ""
)
FetchContent_MakeAvailable(imgui)

set(IMGUI_SOURCES
  "${imgui_SOURCE_DIR}/imgui.cpp"
  "${imgui_SOURCE_DIR}/imgui_demo.cpp"
  "${imgui_SOURCE_DIR}/imgui_draw.cpp"
  "${imgui_SOURCE_DIR}/imgui_tables.cpp"
  "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
)
if(WIN32)
  list(APPEND IMGUI_SOURCES
    "${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_dx12.cpp")
elseif(APPLE)
  FetchContent_Declare(glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
    UPDATE_DISCONNECTED TRUE)
  FetchContent_MakeAvailable(glfw)
  list(APPEND IMGUI_SOURCES
    "${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp"
    "${imgui_SOURCE_DIR}/backends/imgui_impl_metal.mm")
  set(IMGUI_GLFW_TARGET glfw)
else()
  message(FATAL_ERROR "FcEngine supports Windows (Direct3D 12) and macOS (Metal) only.")
endif()

add_library(imgui STATIC ${IMGUI_SOURCES})
target_include_directories(imgui PUBLIC "${imgui_SOURCE_DIR}" "${imgui_SOURCE_DIR}/backends")
target_compile_features(imgui PUBLIC cxx_std_20)
if(IMGUI_GLFW_TARGET)
  target_link_libraries(imgui PRIVATE ${IMGUI_GLFW_TARGET})
endif()
if(APPLE)
  target_link_libraries(imgui PRIVATE "-framework Metal" "-framework QuartzCore" "-framework Cocoa")
endif()

add_library(FcEditorUI STATIC "FcEditor/EditorUI.cpp" "FcEditor/EditorUI.h")
target_include_directories(FcEditorUI PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/FcEditor")
target_compile_definitions(FcEditorUI PRIVATE FCEDITOR_LAYOUT_FILE=\"${CMAKE_CURRENT_SOURCE_DIR}/imgui.ini\")
target_link_libraries(FcEditorUI PUBLIC imgui)
target_compile_features(FcEditorUI PUBLIC cxx_std_20)

if(WIN32)
  FetchContent_Declare(DirectX-Headers
    GIT_REPOSITORY https://github.com/microsoft/DirectX-Headers.git
    GIT_TAG v1.614.1
    GIT_SHALLOW TRUE
    UPDATE_DISCONNECTED TRUE)
  FetchContent_MakeAvailable(DirectX-Headers)

  file(GLOB _WIN_SDK_BIN_DIRS "C:/Program Files (x86)/Windows Kits/10/bin/10.*/x64")
  list(SORT _WIN_SDK_BIN_DIRS COMPARE NATURAL ORDER DESCENDING)
  find_program(DXC_EXECUTABLE NAMES dxc.exe HINTS ${_WIN_SDK_BIN_DIRS})
  if(NOT DXC_EXECUTABLE)
    message(WARNING "dxc.exe not found; DXR shader compilation will be unavailable.")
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
endif()

# Include the engine library and its editor application.
if(WIN32)
  add_subdirectory ("FcEngine")
endif()
add_subdirectory ("FcEditor")

set_target_properties(FcEditor FcEditorUI imgui PROPERTIES
  RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin"
)
if(WIN32)
  target_compile_definitions(FcEngine PRIVATE
    FCENGINE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Assets/Models"
    FCENGINE_SCENE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/Assets/Scene")
  set_target_properties(FcEngine PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
endif()
