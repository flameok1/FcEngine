if(WIN32)
  add_executable(FcEditor WIN32 "FcEditor.cpp")
  target_link_libraries(FcEditor PRIVATE FcEngine FcEditorUI)
else()
  add_executable(FcEditor "FcEditorMac.mm" "../FcEngine/Rendering/Metal/MetalSceneRenderer.mm" "../FcEngine/Core/Scene.cpp" "../FcEngine/Core/Camera.cpp" "../FcEngine/Core/Model.cpp")
  target_compile_definitions(FcEditor PRIVATE
    FCENGINE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../Assets/Models"
    FCENGINE_SCENE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../Assets/Scene")
  set_source_files_properties(FcEditorMac.mm ../FcEngine/Rendering/Metal/MetalSceneRenderer.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
  target_include_directories(FcEditor PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/../FcEngine")
  target_link_libraries(FcEditor PRIVATE FcEditorUI imgui glfw "-framework Metal" "-framework QuartzCore" "-framework Cocoa")
endif()
target_compile_features(FcEditor PRIVATE cxx_std_20)
