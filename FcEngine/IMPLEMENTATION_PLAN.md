# FcEngine 實作規劃方案（第一階段：Unity 風格編輯器與 DXR 光線追蹤驗證）

本文件依據 [goal.md](file:///d:/git/FcEngine/FcEngine/goal.md) 與現有專案架構，規劃 **FcEngine / FcEditor** 第一階段的技術設計與實作步驟，並為後續「可編譯上架」與「深度支援 AI」的長期目標保留乾淨的擴充介面。

---

## 1. 現況盤點 (Current State)

根據目前專案檔案，已完成與尚缺的基礎能力如下：

- **建置系統**：CMake + Ninja（[CMakeLists.txt](file:///d:/git/FcEngine/FcEngine/CMakeLists.txt)、[CMakePresets.json](file:///d:/git/FcEngine/FcEngine/CMakePresets.json)），已透過 `FetchContent` 引入 `DirectX-Headers v1.614.1`，編譯目標為 `FcEngine`（Shared Library）與 `FcEditor`（Win32 Executable）。
- **視窗與引擎入口**：`FcEngine::FEngine` 與 `FWin::FWin32App`（[FcEngine.h](file:///d:/git/FcEngine/FcEngine/FcEngine/FcEngine.h)、[FWin32App.h](file:///d:/git/FcEngine/FcEngine/FcEngine/FWin/FWin32App.h)）已建立基本視窗訊息迴圈與 `OnRender()` 呼叫。
- **渲染與場景基礎**：`FDX::Dx12Core`（[Dx12Core.h](file:///d:/git/FcEngine/FcEngine/FcEngine/Dx/Dx12Core.h)）已實作 DX12 光柵化管線、OBJ 模型載入、內建幾何體（Cube / Sphere / Cylinder / Floor / Torus）、自由攝影機移動（WASD + 滑鼠），以及 [Scene.h](file:///d:/git/FcEngine/FcEngine/FcEngine/Dx/Scene.h) 中的 `Scene`、`GameObject` 樹狀階層、`Transform`、`PointLight` 與 `CreateDefaultScene()`。
- **第一階段尚缺項目**：
  1. **Unity 風格編輯器 UI 框架**：目前直接將 3D 畫面畫滿整個 SwapChain BackBuffer，尚無 Docking 面板（Hierarchy、Scene View、Game View、Inspector、Toolbar）。
  2. **離屏渲染 (Offscreen Viewport Rendering)**：尚未將 3D 場景渲染至獨立 Texture (SRV)，無法嵌入 UI 視窗中並支援面板縮放。
  3. **編輯模式 / 執行模式狀態機**：尚無 Edit Mode 與 Play Mode 切換機制。
  4. **DirectX Raytracing (DXR) 管線**：尚未偵測 `ID3D12Device5` / Raytracing Tier、建置 BLAS/TLAS 與 RTPSO，也無法在執行時開關 Ray Tracing。

---

## 2. 整體架構與 AI 友善設計原則

即使第一階段尚未實作 AI 功能與場景編輯，架構設計需遵循以下原則，確保後續無痛擴充：

1. **Runtime (`FcEngine`) 與 Editor (`FcEditor`) 職責分離**：
   - `FcEngine` 負責場景資料結構（`Scene` / `GameObject`）、渲染後端（Rasterization + DXR）與模擬執行。未來「編譯出獨立遊戲上架」時，只需連結 `FcEngine` 而不需包含 `FcEditor` UI。
2. **渲染後端與平台抽象（對應未來 OpenGL / 手機 / 網頁版）**：
   - 目前 [FcEngine.h](file:///d:/git/FcEngine/FcEngine/FcEngine/FcEngine.h) 已預留 `RenderBackend::DirectX12` 與 `RenderBackend::OpenGL`，但現有 `Dx12Core` 與 `Model.h` 直接耦合了 DX12 資源（`ComPtr<ID3D12Resource>`）與 Win32 API。
   - 第一階段重構時，必須將「CPU 端場景與幾何資料」與「GPU 端渲染後端（`IRenderBackend`）」解耦，讓 `Scene`、`Camera`、`EditorUI` 完全不直接 `#include <d3d12.h>`，確保未來可無痛新增 `OpenGLBackend`（以及對應手機的 OpenGL ES、網頁版的 WebGL / Emscripten）。
   - **Ray Tracing 能力分級與降級**：DXR 僅在支援的 DX12 硬體上啟用；當切換至 OpenGL / 手機 / 網頁後端時，透過 `BackendCapabilities` 自動關閉 RT 並走標準光柵化管線，上層邏輯與場景資料完全共用。
3. **純資料驅動的狀態與命令介面**：
   - 編輯器操作（如切換 Play/Stop、開關 Ray Tracing、選取 `GameObject`、調整攝影機）透過明確的狀態結構（如 `EditorState`、`RenderSettings`）控制，而非寫死在 Win32 事件內。未來 AI Agent（透過 MCP 或內建 Tool Calling）可直接讀寫相同的場景與控制介面。
4. **遵循專案規範 ([AGENTS.md](file:///d:/git/FcEngine/FcEngine/AGENTS.md))**：
   - 所有 DirectX COM 物件統一使用 `Microsoft::WRL::ComPtr` 管理生命週期。
   - 回傳 `HRESULT` 的 DirectX API 呼叫統一以專案 `ThrowIfFailed()` 巨集包裝（需補齊並統一使用於新增程式碼）。
   - 數學運算使用 `DirectXMath`（`XMFLOAT3`、`XMMATRIX`），並明確區分光柵化 Constant Buffer 與 DXR `3x4` Instance Transform 的矩陣轉置規範。

---

## 3. 第一階段實作方案（分 4 個 Milestone）

### Milestone 1：建置環境與工具鏈準備（ImGui + DXC）

- **引入 Dear ImGui（Docking 分支）**：
  - 在根目錄 [CMakeLists.txt](file:///d:/git/FcEngine/FcEngine/CMakeLists.txt) 使用 `FetchContent` 引入 `ocornut/imgui`（`docking` branch），啟用 `ImGuiConfigFlags_DockingEnable`，並搭配 `imgui_impl_win32` 與 `imgui_impl_dx12`。
  - 在 `FWin32App::WndProc` 轉發視窗訊息給 `ImGui_ImplWin32_WndProcHandler`，並支援視窗 `WM_SIZE` 事件通知 `Dx12Core` 重建 SwapChain。
- **整合 DXC (DirectX Shader Compiler)**：
  - 現有的 `d3dcompiler` 僅支援 Shader Model 5.x，**無法編譯 DXR 所需的 `lib_6_3` / `lib_6_5` Raytracing Shader**。
  - 需透過 Windows SDK 的 `dxcompiler.lib` / `dxil.dll`（或 CMake 自訂指令呼叫 `dxc.exe` 預先編譯為 `.dxil`），建立 DXR Shader 編譯流程。

---

### Milestone 2：渲染後端抽象 (`IRenderBackend`) 與離屏渲染

為了讓架構支援「編輯器 Viewport 顯示」以及未來「切換 OpenGL / OpenGL ES (手機) / WebGL (網頁)」，本階段需將 `Dx12Core` 抽象化並拆分職責：

1. **定義 `IRenderBackend` 與跨後端資源分離**：
   - 將目前寫在 [Model.h](file:///d:/git/FcEngine/FcEngine/FcEngine/Dx/Model.h) 的 `ID3D12Resource` 拆出，改為 CPU 端通用 `MeshData`（頂點/索引陣列，與 API 無關），由各後端（`Dx12Backend`，未來 `OpenGLBackend`）自行上傳為對應的 GPU Buffer。
   - `IRenderBackend` 對外提供統一介面：`Initialize()`、`Resize()`、`BeginFrame()`、`RenderScene(const Scene&, const Camera&, const RenderSettings&)`、`GetViewportTextureHandle()`（回傳抽象化的 `void*` / `ImTextureID`，DX12 傳回 SRV GPU Handle，未來 OpenGL 傳回 `GLuint` Texture ID）、`GetCapabilities()`（回報 `supportsRayTracing` 等能力）。
   - **ImGui 後端解耦**：將 `EditorUI` 的面板繪製邏輯與圖形 API 分離，僅透過 `IRenderBackend` 抽象介面取得 Viewport 畫面與執行 UI DrawData 渲染，未來切換 OpenGL 時只需替換 `imgui_impl_dx12` 為 `imgui_impl_opengl3`。
   - **輸入與視窗層預留**：將攝影機控制所需的鍵盤/滑鼠狀態封裝為 `InputState` 結構由視窗層傳入，避免渲染或編輯器核心直接依賴 Win32 API，利於未來跨平台（Android / iOS / Emscripten）。

2. **Viewport Offscreen Render Target**：
   - 在 `Dx12Backend`（原 `Dx12Core`）建立獨立的 `ColorTexture`（`DXGI_FORMAT_R8G8B8A8_UNORM`，同時具備 `ALLOW_RENDER_TARGET` 與 `ALLOW_UNORDERED_ACCESS` 以共用給光柵化 RTV 與 DXR Output UAV）及對應的 `DepthStencil`。
   - 建立共用的 **CBV/SRV/UAV Descriptor Heap**（Shader-Visible），將 Offscreen Texture 的 SRV 提供給 ImGui 的 `ImGui::Image` 顯示。
   - 當 Scene View 或 Game View 面板大小改變時，先透過 GPU Fence 等待執行中的指令完成，再安全重建對應尺寸的 Offscreen Target 與 UAV。

3. **渲染模式控制 (`RenderSettings`)**：
   - 定義：
     ```cpp
     enum class EngineMode { Edit, Play };
     struct RenderSettings
     {
         EngineMode mode = EngineMode::Edit;
         bool enableRayTracingInPlay = true;   // 按下 Play 時是否預設開啟 RT
         bool rayTracingActive = false;        // 目前實際使用的管線開關
         bool rayTracingSupported = false;     // 硬體 DXR 支援狀態
     };
     ```
   - **行為規則**：
     - **Edit 模式**：`rayTracingActive = false`，固定使用光柵化渲染（維持高幀率編輯體驗）。
     - **Play 模式**：依 `enableRayTracingInPlay` 自動開啟 `rayTracingActive`（若硬體支援 DXR），並允許使用者在 Toolbar 即時手動切換開關對比效果。

---

### Milestone 3：Unity 風格編輯器介面 (`FcEditor`)

利用 ImGui DockSpace 實作類似 Unity 的四欄式編輯器佈局（第一階段為唯讀場景檢視，不實作場景修改與 Script）：

1. **Top Toolbar（頂部工具列）**：
   - `Play / Stop` 切換按鈕：切換 `EngineMode::Edit` 與 `EngineMode::Play`。
   - `Ray Tracing` 開關（Checkbox / Toggle）：顯示目前是否啟用 DXR，以及 GPU 是否支援 DXR（不支援時灰階鎖定並顯示原因）。
   - 效能與模式狀態：顯示 FPS、Frame Time (ms) 與當前管線名稱（`Rasterization` / `DXR Raytracing`）。
2. **Hierarchy 面板（左側）**：
   - 遞迴讀取 `Scene` 的 `m_rootObjects` 與 `GameObject::m_children`，以 `ImGui::TreeNodeEx` 呈現預設場景（[CreateDefaultScene](file:///d:/git/FcEngine/FcEngine/FcEngine/Dx/Scene.h)）的階層樹。
   - 支援滑鼠點擊選取某個 `GameObject`，記錄 `selectedObject` 指標供 Inspector 顯示。
3. **Scene View / Game View（中央主要視窗）**：
   - **Scene View**：顯示 Offscreen Texture。僅在滑鼠游標位於 Scene View 區域內且按住右鍵（或視窗聚焦）時，啟用現有的 WASD / QE + 滑鼠視角旋轉，避免操作 UI 時誤移動攝影機。
   - **Game View**（與 Scene View 同區分頁，或可並排停靠）：在 Play 模式聚焦顯示執行畫面與 DXR 渲染結果。
4. **Inspector 面板（右側）**：
   - 顯示目前選取 `GameObject` 的唯讀資訊：名稱、`Transform`（Position / Rotation / Scale）、Renderable 資訊（`ModelId`、Tint、Material）、是否掛載 `PointLight` 及燈光參數。
5. **Console / Status 面板（底部）**：
   - 顯示初始化記錄（GPU 名稱、DXR Tier、Shader 編譯狀態、模式切換日誌）。

---

### Milestone 4：DirectX Raytracing (DXR) 管線整合（技術驗證）

在 `Dx12Core`（或拆分出 `DxrPipeline` 輔助類別）實作基礎 DXR 光線追蹤管線，驗證顯卡硬體光追可行性：

1. **硬體能力檢查與 `ID3D12Device5` 升級**：
   - 在 `InitDevice()` 後透過 `_device.As(&m_dxrDevice)` 取得 `ID3D12Device5`，並呼叫 `CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, ...)` 確認 `RaytracingTier >= D3D12_RAYTRACING_TIER_1_0`。
   - 同步取得 `ID3D12GraphicsCommandList4` 供建置 AS 與呼叫 `DispatchRays()`。
   - 若硬體不支援（或使用 WARP 軟體裝置），將 `rayTracingSupported` 設為 `false`，程式仍可正常以光柵化運行。
2. **幾何資料準備與 BLAS (Bottom-Level Acceleration Structure)**：
   - 由於 DXR TraceRay 需要讀取頂點法線進行著色，需將各 `Model` 的 Vertex Buffer 同時註冊 SRV（或建立統一 Vertex/Material StructuredBuffer），供 ClosestHit Shader 透過 `PrimitiveIndex()` 存取頂點法線與顏色。
   - 在 `InitScene()` 為每個靜態 `Model`（`Cube`, `Sphere`, `Cylinder`, `Floor`, `Torus`）建置一份 **BLAS**（`D3D12_RAYTRACING_ACCELERATION_STRUCTURE_BUILD_FLAG_PREFER_FAST_TRACE`）。
3. **TLAS (Top-Level Acceleration Structure) 每幀更新**：
   - 依 `RenderQueue` 中的每個 `RenderItem` 填入 `D3D12_RAYTRACING_INSTANCE_DESC`：
     - 將 `RenderItem::world` 轉為 `3x4` row-major 矩陣寫入 `Transform`。
     - 設定 `InstanceID`（對應至 Instance Material/Tint Buffer 索引）與 `AccelerationStructure` 位址（指向對應 `ModelId` 的 BLAS）。
   - 每幀在 Play + RT 啟用時執行 `BuildRaytracingAccelerationStructure` 建立/更新 TLAS，並插入 `D3D12_RESOURCE_BARRIER_TYPE_UAV`。
4. **DXR Pipeline State Object (RTPSO) 與 Shader Binding Table (SBT)**：
   - 撰寫 `FcEngine/Dx/raytracing.hlsl`（編譯為 `lib_6_3`）：
     - `RayGenShader`：依攝影機 `InvViewProj` 矩陣從像素中心發射主光線，將結果寫入 `RWTexture2D<float4> gOutput`。
     - `ClosestHitShader`：讀取命中三角形法線與材質，計算方向光 / 點光源著色、發射 **Shadow Ray** 產生精準硬陰影，並對高反光材質發射 **1 次反射光線 (Reflection Ray)**，讓使用者在 Play 模式開啟 RT 時能直觀看到與光柵化的畫質差異。
     - `MissShader`（Primary Miss + Shadow Miss）：回傳天空漸層色或標記無遮蔽。
   - 建立 Global Root Signature（綁定 TLAS SRV、Output UAV、Scene/Camera/Light Constant Buffer、Instance/Vertex SRV）與 `ID3D12StateObject`（RTPSO）。
   - 建置 SBT Buffer（RayGen、Miss、HitGroup 三區段並對齊 `D3D12_RAYTRACING_SHADER_RECORD_BYTE_ALIGNMENT`）。
5. **DispatchRays 與顯示輸出**：
   - 當 `rayTracingActive == true` 時，切換至 `ID3D12GraphicsCommandList4`，綁定 Descriptor Heap、Compute Root Signature 與 RTPSO，呼叫 `DispatchRays()` 寫入 Offscreen Texture UAV，再將資源狀態轉換為 `PIXEL_SHADER_RESOURCE` 供 ImGui 顯示。

---

## 4. 建議檔案結構異動

```text
FcEngine/
├── CMakeLists.txt                  # 新增 imgui (docking) FetchContent 與 dxcompiler 連結
├── FcEngine/
│   ├── FcEngine.h / FcEngine.cpp   # 擴充 RenderSettings / Editor 整合進入點
│   ├── FWin/FWin32App.cpp          # 整合 ImGui WndProc 與 WM_SIZE Resize 處理
│   └── Dx/
│       ├── IRenderBackend.h        # (新增) 跨 API 渲染後端介面 (DX12 / 未來 OpenGL / WebGL)
│       ├── Dx12Core.h / .cpp       # 實作 IRenderBackend：Offscreen Target、ImGui、Raster/DXR 分流
│       ├── DxrPipeline.h / .cpp    # (建議拆分) BLAS/TLAS、RTPSO、SBT 管理
│       ├── raytracing.hlsl         # (新增) DXR RayGen / ClosestHit / Miss Shaders
│       ├── Model.h                 # 拆分為 CPU 通用 MeshData 與各後端 GPU Mesh 資源
│       └── Scene.h / Scene.cpp     # 提供 GameObject 唯讀檢視與唯一 ID / 走訪介面
└── FcEditor/
    ├── CMakeLists.txt
    ├── FcEditor.cpp                # 啟動 Editor UI 迴圈
    └── EditorUI.h / EditorUI.cpp   # (建議新增) Unity 風格面板繪製與攝影機輸入控制
```

---

## 5. 第一階段驗收標準 (Definition of Done)

1. **建置成功**：`x64-debug` / `x64-release` 透過 CMake + Ninja 編譯無錯誤，執行 `FcEditor.exe` 正常開啟視窗。
2. **Unity 風格編輯介面**：畫面包含 Top Toolbar、Hierarchy、Scene View / Game View、Inspector 與 Console 面板，可自由拖曳/停靠；Hierarchy 正確列出預設場景的 `GameObject` 階層，點擊後 Inspector 顯示對應唯讀屬性。
3. **場景攝影機漫遊**：在 Scene View 內可使用滑鼠右鍵 + WASD / QE 順暢移動與旋轉攝影機瀏覽預設場景。
4. **Ray Tracing 開關與 Play 模式驗證**：
   - 編輯模式預設使用光柵化渲染。
   - 按下 `Play` 後可自動（或透過開關手動）切換至 DXR 硬體光線追蹤管線，畫面中可見到與光柵化不同的光追陰影/反射效果；按下 `Stop` 或關閉 RT 開關可無縫切回光柵化且無 GPU 資源洩漏或裝置遺失 (Device Removed)。
   - 在不支援 DXR 的環境下能偵測並安全降級為光柵化，不會閃退。

---

## 6. 後續階段路線圖預告 (Phase 2+ Roadmap)

第一階段驗證完成後，將依序推進以下階段以達成 [goal.md](file:///d:/git/FcEngine/FcEngine/goal.md) 的完整願景：

- **Phase 2（場景編輯與序列化）**：實作 Gizmo（移動/旋轉/縮放）、Inspector 即時修改屬性、新增/刪除 `GameObject`，並將 `Scene` 序列化為 JSON 格式存檔/讀檔。
- **Phase 3（Scripting、多後端與獨立打包上架）**：
  - 加入元件腳本系統（C++ 熱重載或嵌入式腳本語言）。
  - 實作 `OpenGLBackend`（接上 [FcEngine.h](file:///d:/git/FcEngine/FcEngine/FcEngine/FcEngine.h) 既有的 `RenderBackend::OpenGL` 列舉），並依目標平台延伸至 **OpenGL ES（Android / iOS）** 與 **WebGL（Emscripten 網頁版）**；對應導入跨平台視窗/輸入層（如 SDL3 / GLFW）與 Shader 跨編譯流程（如 HLSL/SPIR-V 轉 GLSL）。
  - 實作「Export / Build Standalone」功能，將 `FcEngine` Runtime 與打包後的場景/資產輸出為可獨立執行上架的桌面、手機或網頁應用程式。
- **Phase 4（AI-Native 編輯器核心）**：基於 Phase 2 的 JSON 場景模型與命令系統，內建 AI Assistant 面板與 **MCP (Model Context Protocol) Server**，讓外部或內建 AI 能直接透過自然語言生成場景物件、調整材質與燈光、自動生成行為腳本並即時在編輯器中預覽執行。
