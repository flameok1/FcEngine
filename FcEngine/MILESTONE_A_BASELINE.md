# Milestone A: Windows scene baseline

This checklist records the current default scene and interaction contract for comparing renderer changes. The source of truth for values is `CreateDefaultScene()` in `FcEngine/Core/Scene.cpp`.

## Scene and view

- Camera starts at `(6.5, 5.2, -8.5)`, yaw `-0.652`, pitch `-0.470`, vertical FOV `45°`, near/far `0.1/100`.
- Left-handed coordinates; row-major matrices, row vectors, translation in row 4. Local composition is scale, then roll/pitch/yaw rotation, then translation, then parent world.
- Scene root contains a blue rotating cube at `(-2.2, -0.55, 0)`, amber rotating sphere at `(0, -0.05, 0)`, teal rotating cylinder at `(2.2, -0.45, 0)`, blue rotating torus at `(0, 0.15, 2.25)`, three colored point-light markers, and the floor/grid surface.
- Key light direction/intensity `(-0.45, 0.82, -0.35, 0.58)`, warm white. Fill light `(0.65, 0.35, 0.55, 0.16)`, cool blue. Point lights: orange `(-2.2,1.65,0.25)`, blue `(0,1.9,1.55)`, pink `(2.2,1.65,0.25)`.
- Edit mode renders rasterization. Play toggles the existing runtime state; DXR control is enabled only when the backend reports support and Play is active.

## Viewport controls and editor surface

- Scene View resizes its offscreen target to the available panel size.
- Camera control is active over the Scene View while focused; right mouse drag rotates, WASD moves horizontally, and Q/E move vertically. Movement speed is `5` units/second.
- Current Windows editor surface provides a dockspace, Scene View, and FcEngine Status panel with backend/device, DXR, Play/Stop, viewport size, FPS, and frame time.

## Screenshot capture

Store a clean Windows reference capture at `docs/baselines/windows-milestone-a.png` after launching `FcEditor` with the default layout and no active selection. This workspace is running on macOS and cannot launch the Windows DX12 executable, so the screenshot must be captured on the Windows build host. Keep the image alongside this checklist when available.
