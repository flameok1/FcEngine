add_executable(FcEditor WIN32
  "FcEditor.cpp"
)

target_link_libraries(FcEditor PRIVATE FcEngine)
target_compile_features(FcEditor PRIVATE cxx_std_20)
