# FcEngine

FcEngine builds its Direct3D 12 engine and editor on Windows. On macOS, CMake builds a GLFW/Metal ImGui editor shell. The Metal path currently renders the editor UI; the 3D scene renderer is still Windows-only because scene data and camera math depend on DirectXMath and the scene implementation is coupled to Direct3D 12.

## macOS setup

Install Xcode (with the macOS SDK), CMake, Ninja, and Visual Studio Code with the Microsoft C/C++ and CMake Tools extensions. For example, with Homebrew:

```sh
xcode-select --install
brew install cmake ninja
```

Open this repository folder in VS Code. Select **macos-debug** in the CMake status bar (or run **CMake: Select Configure Preset**), then run **CMake: Configure**, **CMake: Build**, and **CMake: Launch**. The executable is `out/build/macos-debug/bin/FcEditor`.

The same steps can be run in Terminal:

```sh
cmake --preset macos-debug
cmake --build out/build/macos-debug
./out/build/macos-debug/bin/FcEditor
```

Run `./mac-init.sh` once to check the macOS prerequisites and install missing CMake/Ninja through Homebrew. Then run `./mac-run.sh` whenever you want to configure, build, and launch the editor.

CMake downloads GLFW and Dear ImGui through FetchContent during the first configure, so an internet connection is needed once. Metal is supplied by the macOS SDK.

## Windows

Use the existing `x64-debug` or `x64-release` CMake preset in Visual Studio or VS Code with the Windows SDK and DirectX Shader Compiler installed.
