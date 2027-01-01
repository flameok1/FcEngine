# FcEngine 實作規劃方案（跨平台中間層：Windows DX12 + macOS Metal）

本文件依據 [goal.md](file:///d:/git/FcEngine/FcEngine/goal.md) 與現有專案架構，規劃 **FcEngine / FcEditor** 第一階段的技術設計與實作步驟，並為後續「可編譯上架」與「深度支援 AI」的長期目標保留乾淨的擴充介面。

---

## 1. 現況盤點 (Current State)

根據目前專案檔案，已完成與尚缺的基礎能力如下：

- **建置系統**：CMake + Ninja（[CMakeLists.txt](file:///d:/git/FcEngine/FcEngine/CMakeLists.txt)、[CMakePresets.json](file:///d:/git/FcEngine/FcEngine/CMakePresets.json)），已透過 `FetchContent` 引入 `DirectX-Headers v1.614.1`，編譯目標為 `FcEngine`（Shared Library）與 `FcEditor`（Win32 Executable）。
- **視窗與引擎入口**：`FcEngine::FEngine` 與 `FWin::FWin32App`（[FcEngine.h](file:///d:/git/FcEngine/FcEngine/FcEngine/FcEngine.h)、[FWin32App.h](file:///d:/git/FcEngine/FcEngine/FcEngine/FWin/FWin32App.h)）已建立基本視窗訊息迴圈與 `OnRender()` 呼叫。
- **渲染與場景基礎**：`FDX::Dx12Core`（[Dx12Core.h](file:///d:/git/FcEngine/FcEngine/FcEngine/Dx/Dx12Core.h)）已實作 DX12 光柵化管線、OBJ 模型載入、內建幾何體（Cube / Sphere / Cylinder / Floor / Torus）、自由攝影機移動（WASD + 滑鼠），以及 [Scene.h](file:///d:/git/FcEngine/FcEngine/FcEngine/Dx/Scene.h) 中的 `Scene`、`GameObject` 樹狀階層、`Transform`、`PointLight` 與 `CreateDefaultScene()`。
- **Windows 目前缺少/未完成項目**：
  1. **完整 Unity 風格 Editor**：已有 Docking、Scene View、status 與 Play/Stop 雛形；Hierarchy、Inspector、完整 Toolbar/Console 尚未完成。
  2. **DXR 真正渲染管線**：目前程式會查詢 DXR capability，但尚未看到 BLAS/TLAS、RTPSO/SBT 和 `DispatchRays()` 場景路徑；Ray Tracing 開關目前不能視為完整功能。
  3. **跨平台共用層**：Windows engine 仍和 Win32/DX12/DirectXMath 綁定，macOS 目前另有獨立 Metal ImGui shell，兩者尚未共用 Scene、Camera、Editor 或 renderer contract。

### 跨平台現況修正（依目前 repository）

這份計畫早期內容有部分已過時，執行時以程式碼為準：Windows 已有 DX12 場景、ImGui Docking、離屏 Scene View、Play/Edit 與光柵化；DX12 只查詢 DXR capability，尚未實作實際 ray tracing dispatch。macOS 目前只有 GLFW + Metal 的 ImGui shell，**沒有共用 Windows 的編輯器 UI，也沒有 Metal 場景 renderer**。因此「Mac 至少看到與 Windows 同一個預設場景」是新的跨平台里程碑，不是目前已完成的能力。

## 2. 跨平台中間層方案（Windows DX12 + macOS Metal）

### 2.1 目標與範圍

- Windows 保留現有 DX12 場景、編輯器操作和 DXR 能力；重構期間每個里程碑都能建置並啟動 Windows 版。
- macOS 使用 Metal 顯示同一個預設 Scene，包含相同 GameObject 變換、幾何、材質、方向光、點光源、地板格線和攝影機漫遊，並使用同一套 ImGui 編輯器面板。
- DXR 是 DX12 backend 的可選能力。Metal 初版使用光柵化；共用 API 回報能力後，Editor 隱藏或停用不可用的 DXR 控制項，不讓平台差異滲入 Scene/Editor 狀態模型。
- 這階段先支援 Windows 桌面與 macOS 桌面。iOS、Android、Web、場景編輯、腳本和 AI 工具介面保留擴充點，不列入「Mac 與 Windows 畫面一致」的阻塞條件。

### 2.2 分層與所有權

```text
FcEditor (共用 ImGui 面板與編輯器狀態)
  ├── IPlatformWindow / InputState
  │     ├── Win32Platform
  │     └── GLFW/CocoaPlatform
  ├── EngineCore (Scene、GameObject、Camera、MeshData、RenderSettings)
  └── IRenderBackend
        ├── Dx12Renderer (Windows；Raster + optional DXR)
        └── MetalRenderer (macOS；Raster)
```

- **EngineCore** 只放 CPU 端資料與平台無關邏輯，不包含 `d3d12.h`、Metal/Objective-C 型別、Win32 handle 或 ImGui backend header。`Scene` / `GameObject` 提供唯讀走訪器和穩定 ID；GPU 資源由 renderer 管理。
- **數學**：建立 `FcEngine/Math/` 平台無關數學 API（`Vector2/3/4`、`Quaternion`、`Matrix4` 及必要運算），`Transform`、`Camera`、Scene 常數改用它。DX12/Metal shader ABI 的打包與矩陣轉換只在 renderer 邊界做。保留現有左手座標系、角度單位、透視範圍和物件 transform 語義，先避免畫面鏡像或深度差異；不可在通用 header 暴露 `XMFLOAT*` / `XMMATRIX`。第一步先盤點現有矩陣乘法與轉置，再固定一套明確規約，不能只因 GLM 或 Metal 慣例而直接改座標系。
- **幾何與材質**：`MeshData`、頂點、索引、材質參數是 CPU 共用資料。每個 renderer 私有持有 GPU buffer/texture/pipeline；不把 DX12 `ComPtr`、Metal `id<MTLResource>` 或裸 GPU 指標塞進 `Model` / `Scene`。
- **渲染介面**：`IRenderBackend` 管理 initialize/resize/frame、scene render、capabilities 和 viewport 輸出。以明確的 viewport texture handle/操作描述取代不透明 `void*`；平台 backend 負責將自己的 texture 接到對應 ImGui renderer。避免把 `GLuint` 或 `ImTextureID` 當作跨平台資源型別。
- **UI**：Hierarchy、Scene View、Inspector、Toolbar、Console 與 Play/Edit 狀態放在共用 `EditorUI`，平台入口只建立視窗、輸入和 graphics backend。ImGui GLFW/Metal、Win32/DX12 glue 留在平台 adapter，不在兩份 main 裡複製面板邏輯。
- **shader**：先以同一份 shader 行為規格維護 HLSL(DX12) 與 MSL(Metal) 兩份 raster shader，並共用已命名的常數資料布局測試/檢查。不要把 DXR shader 假設可直接翻譯到 Metal；Metal backend 初版宣告不支援 RT，DX12 繼續使用 DXR shader。
- **資產與路徑**：核心資產識別使用 UTF-8 相對路徑/資產 ID；OS 檔案開啟及路徑解析留在 platform/asset 層。移除以 `std::wstring` 作為共用 API 的要求，避免 macOS 檔案載入不相容。
- **平台 API**：`FEngine.h` 不可在公開跨平台入口暴露 `HINSTANCE`、`WCHAR`。建立平台無關 `ApplicationConfig`/`Run()`，Win32 和 Cocoa/GLFW adapter 各自轉換 OS event 到 `InputState`。

### 2.3 需要先處理的後端設計問題

1. 目前 `Scene.h` / `Camera.h` include DirectXMath；Apple SDK 不提供它，這會在編譯共用場景前就卡住 Metal target。
2. `Dx12Core` 同時擁有視窗呈現、scene GPU 資源、raster/DXR、ImGui backend 和 viewport texture。新增 `MetalRenderer` 前要把 CPU scene 和 editor UI 從 DX12 類別依賴鏈拆出。
3. 目前 `IRenderBackend` 的 `void* GetViewportTextureHandle()` 沒有跨 API 生命週期/同步/ImGui 綁定規則。需要明確的 backend-owned viewport image registration，resize 時由 backend 安全重建，Editor 不保留失效 texture handle。
4. shader 目前是 HLSL；Metal 需 MSL 或一套明確的跨編譯工具鏈。第一版用 paired HLSL/MSL 可降低建置工具風險，但要逐項比對常數 buffer layout、矩陣、光照和色彩轉換。
5. `Model.cpp` 的 OBJ loader 使用寬字串路徑與 Windows 假設；需要抽離資產路徑與讀取，且確認法線、索引、非 ASCII 路徑在 macOS 一致。
6. 現有 Mac shell 與 Windows editor loop 是兩個入口；只接上 Metal ImGui backend 不會得到同一份 Scene、Play/Edit、camera controls 或面板。

### 2.4 分階段實作與驗收

**Milestone A：固定 Windows 基準與共用資料契約**

- 記錄目前預設場景的視角、物件位置/顏色/材質、光源、viewport 操作和 UI 面板行為，作為 Windows/Metal parity checklist；建立可重複參照的 Windows 截圖。
- 新增平台無關數學型別與明確座標/矩陣規約，逐步將 Transform、Camera、Scene、RenderQueue、Light 資料轉離 DirectXMath。先讓 DX12 backend 適配新型別，Windows 畫面與控制保持一致。
- `Model` 只產生/載入 `MeshData`；整理 Scene 公開走訪、GameObject ID 和可讀屬性，Editor 不直接碰私有節點。
- **驗收**：Windows build 和既有預設場景正常；數學/場景 headers 不再需要 DirectX SDK。

**Milestone B：共用 Editor 與平台視窗/輸入入口**

- 抽出 `EditorUI` 和 engine frame loop；Windows 入口改成 adapter，macOS GLFW/Cocoa 入口也呼叫同一 EditorUI/EngineCore。
- 統一 resize、DPI/framebuffer 尺寸、keyboard/mouse、右鍵捕獲/焦點、關閉事件行為。Camera 僅消費 `InputState`。
- 把目前 Windows 的 DockSpace、Scene View、Hierarchy/Inspector/Toolbar/Status 面板逐步移到共用 UI 模組；兩平台使用同一個 `CreateDefaultScene()` 和相同 Edit/Play 狀態。
- **驗收**：Windows UI 操作不退化；macOS 顯示相同面板與同一份 scene state（此階段可先用簡單 renderer placeholder）。

**Milestone C：DX12 renderer 轉為正式 backend**

- 把 `Dx12Core` 的 DX12 資源與 pipeline 保留在 DX12 target；透過 `IRenderBackend` 接收共用 Scene/Camera/RenderSettings/MeshData。
- 整理 viewport color/depth resource、resize/fence、ImGui DX12 texture 註冊與資源生命週期。DXR 以 capability extension 接在 DX12 backend，不進共用核心。
- **驗收**：Windows raster 畫面、面板、camera 操作、Play/Edit 和 DXR 支援狀態與基準一致。

**Milestone D：Metal raster scene renderer**

- macOS CMake target 編譯 Objective-C++ Metal adapter、Metal renderer、Metal ImGui backend；不連 OpenGL。
- 建立 CAMetalLayer/swapchain、depth target、viewport offscreen color/depth texture、Metal buffers、render pipeline、resize 和同步流程。
- 實作與 DX12 raster 對應的 MSL shader：vertex transform/normal、key/fill/point lights、material、floor grid/fog、gamma/tone mapping；使用相同 MeshData 和 Scene constants 語義。
- 把 Metal viewport texture 顯示在共用 Scene View；完成同一套 camera controls 和 Play/Edit。Metal capabilities 回報 `supportsRayTracing=false`，UI 顯示 Rasterization。
- **驗收（本需求核心）**：macOS 可從 CMake build/run；出現和 Windows 同一預設場景、物件構成/配色/燈光觀感相符的畫面；camera 漫遊、dock 面板、resize、Play/Stop 可用。畫面可接受小幅 raster/GPU 差異，但場景內容與操作不可缺項。

**Milestone E：雙平台 parity 與穩定性**

- 對照 parity checklist 檢查場景、光源、材質、色彩、視窗縮放、DPI、相機方向/速度、viewport resize 和 UI 狀態。
- 加入兩平台 renderer capability/status 訊息、初始化錯誤回報、資源清理與 resize/minimize 邊界處理；確保缺少 DXR 時仍用 raster。
- **驗收**：Windows DX12 與 macOS Metal 都能用相同 Scene/Editor 功能；差異只在明示的平台 capability（DXR）。

**Milestone F：Play 模式 DXR 與後續 Metal RT 評估**

- 依本文件 DXR 細節完成 Windows BLAS/TLAS、RTPSO/SBT、shader 和 dispatch；Play 才可啟用，Edit 固定 raster。unsupported hardware 要回 raster，UI 顯示原因。
- Windows DXR 完成後，以目標 Mac 型號/最低部署版本盤點 Metal ray tracing availability，再決定是否新增 Metal RT pipeline；不影響 Milestone D 的 raster scene parity。
- **驗收**：DX12 支援硬體在 Play 可切 raster/DXR，unsupported Windows 和 Metal 初版保持正常 raster；同一 RenderSettings UI 依 capabilities 呈現狀態。

### 2.5 之後納入共用層的功能

- Scene serialization/asset database：序列化只讀寫平台無關 scene/resource description，不存 GPU handles；支援 UTF-8 資產 ID、版本和缺檔錯誤。
- Editor command model：選取、Play/Stop、設定、未來 transform/material 修改都走可記錄/撤銷的命令。此層是後續 AI tool/MCP 的穩定入口，AI 不直接操作 GPU backend 或 UI widget。
- Runtime/export：Editor 與 Runtime 共用 EngineCore、資產載入和 renderer；Editor-only UI 不被打包到遊戲 runtime。各平台 exporter 產生平台 target 所需 app/資產。
- Android/iOS/Web：當桌面中間層穩定後再加 Vulkan/Metal mobile/WebGPU 等後端與 app lifecycle adapter；不要把桌面 Metal backend 直接視為 iOS app 已完成。
- DXR/Metal RT：同一份 scene/render settings 可在 Play 模式要求 RT，但由 backend capability 決定是否可用。先完成 Windows DXR，再評估目標 macOS/GPU 的 Metal ray tracing 支援範圍；不支援時回到 raster。場景與流程一致，不要求不同 RT API 逐像素相同。

---

## 3. AI 友善與 Runtime/Editor 原則

跨平台分層以第 2 節為準。這一節補上 goal.md 的長期要求，避免為了眼前 Metal port 把未來工具鏈綁死：

1. **Runtime 與 Editor 分離**：EngineCore、資產載入和 renderer 可被獨立遊戲 runtime 重用；Hierarchy、Inspector、Console、AI Assistant 等 editor UI 不進入 runtime app。
2. **純資料狀態與命令介面**：Play/Stop、選取物件、攝影機和後續場景修改透過明確狀態/命令表示。未來 AI Agent/MCP 使用同一命令層，具備驗證、結果回報、撤銷和記錄能力，不直接操作 ImGui widget 或 GPU 資源。
3. **可序列化的場景模型**：GameObject 有穩定 ID；場景、Transform、材質/燈光引用與資產 ID 能以版本化格式讀寫。GPU handle、平台視窗 handle 和 shader pipeline state 不序列化。
4. **平台原生資源生命週期**：Windows DX12 COM 繼續用 `Microsoft::WRL::ComPtr`，DX API `HRESULT` 繼續用 `ThrowIfFailed()`；Metal 的 Objective-C 資源採一致明確的 ARC/ownership 規則。這些型別只存在各自 backend/adapter。

---

## 4. Windows 第一階段功能細節（供跨平台遷移保留）

本節保留原 Windows 編輯器與 DXR 的實作細節，實際跨平台順序和共用介面以第 2 節 Milestone A–E 為準；舊版此處提及 OpenGL、`void*` viewport handle 或 DirectXMath 作共用型別的建議均已由第 2 節取代。

### Milestone 1：建置環境與工具鏈準備（ImGui + DXC）

- **引入 Dear ImGui（Docking 分支）**：
  - 在根目錄 [CMakeLists.txt](file:///d:/git/FcEngine/FcEngine/CMakeLists.txt) 使用 `FetchContent` 引入 `ocornut/imgui`（`docking` branch），啟用 `ImGuiConfigFlags_DockingEnable`，並搭配 `imgui_impl_win32` 與 `imgui_impl_dx12`。
  - 在 `FWin32App::WndProc` 轉發視窗訊息給 `ImGui_ImplWin32_WndProcHandler`，並支援視窗 `WM_SIZE` 事件通知 `Dx12Core` 重建 SwapChain。
- **整合 DXC (DirectX Shader Compiler)**：
  - 現有的 `d3dcompiler` 僅支援 Shader Model 5.x，**無法編譯 DXR 所需的 `lib_6_3` / `lib_6_5` Raytracing Shader**。
  - 需透過 Windows SDK 的 `dxcompiler.lib` / `dxil.dll`（或 CMake 自訂指令呼叫 `dxc.exe` 預先編譯為 `.dxil`），建立 DXR Shader 編譯流程。

---

### Milestone 2：渲染後端抽象 (`IRenderBackend`) 與離屏渲染

此處原始 DX12 viewport 設計作為 Windows baseline 細節；跨平台版本應按第 2 節改成 DX12/Metal，並以明確的 backend-owned viewport image interface 取代 `void*`。

1. **定義 `IRenderBackend` 與跨後端資源分離**：
   - 將目前寫在 `Model` 的 GPU 資源拆出，改為 CPU 端通用 `MeshData`（頂點/索引陣列，與 API 無關），由 `Dx12Renderer` 和 `MetalRenderer` 各自上傳為對應 GPU Buffer。
   - `IRenderBackend` 提供初始化、resize、frame、scene render 和 capabilities；viewport handle 的註冊/取用規則由 backend 封裝，不能把 `void*`、`GLuint` 或 DX12 descriptor 當共用資料型別。
   - **ImGui 後端解耦**：Editor 面板共用；Windows 使用 ImGui DX12 backend，macOS 使用 ImGui Metal backend。Scene View texture 綁定由 renderer/UI adapter 協作完成。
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

## 5. 建議檔案結構異動

```text
FcEngine/
├── CMakeLists.txt                  # 新增 imgui (docking) FetchContent 與 dxcompiler 連結
├── FcEngine/
│   ├── Core/                       # Scene、GameObject、Camera、InputState、RenderSettings、MeshData
│   ├── Math/                       # 平台無關 Vector/Quaternion/Matrix 型別與運算
│   ├── Platform/                   # IPlatformWindow + Win32 / GLFW-Cocoa adapters
│   ├── Rendering/
│   │   ├── IRenderBackend.h        # 共用 scene/frame/capability contract
│   │   ├── Dx12/                   # DX12 raster、viewport、DXR pipeline
│   │   └── Metal/                  # Metal raster、viewport、MSL shaders
│   └── Assets/                     # UTF-8 asset IDs、mesh/material 載入與解析
└── FcEditor/
    ├── CMakeLists.txt
    ├── EditorUI.h / EditorUI.cpp   # 共用 Unity 風格面板和 EditorState
    ├── FcEditor.cpp                # Windows adapter/entry
    └── FcEditorMac.mm              # macOS adapter/entry
```

---

## 6. 第一階段驗收標準 (Definition of Done)

1. **建置成功**：`x64-debug` / `x64-release` 透過 CMake + Ninja 編譯無錯誤，執行 `FcEditor.exe` 正常開啟視窗。
2. **Unity 風格編輯介面**：畫面包含 Top Toolbar、Hierarchy、Scene View / Game View、Inspector 與 Console 面板，可自由拖曳/停靠；Hierarchy 正確列出預設場景的 `GameObject` 階層，點擊後 Inspector 顯示對應唯讀屬性。
3. **場景攝影機漫遊**：在 Scene View 內可使用滑鼠右鍵 + WASD / QE 順暢移動與旋轉攝影機瀏覽預設場景。
4. **Ray Tracing 開關與 Play 模式驗證**：
   - 編輯模式預設使用光柵化渲染。
   - 按下 `Play` 後可自動（或透過開關手動）切換至 DXR 硬體光線追蹤管線，畫面中可見到與光柵化不同的光追陰影/反射效果；按下 `Stop` 或關閉 RT 開關可無縫切回光柵化且無 GPU 資源洩漏或裝置遺失 (Device Removed)。
   - 在不支援 DXR 的環境下能偵測並安全降級為光柵化，不會閃退。
5. **跨平台 Scene parity**：macOS Metal 可啟動共用 Editor，顯示與 Windows 同一份預設 Scene；物件、配色、材質、主要光照與 floor grid 一致，Scene View 可 resize，攝影機漫遊與 Play/Stop 可用。Metal capability 清楚顯示 raster-only，Windows DX12 的 DXR 能力與控制不回歸。

---

## 7. 後續階段路線圖預告 (Phase 2+ Roadmap)

第一階段驗證完成後，將依序推進以下階段以達成 [goal.md](file:///d:/git/FcEngine/FcEngine/goal.md) 的完整願景：

- **Phase 2（場景編輯與序列化）**：實作 Gizmo（移動/旋轉/縮放）、Inspector 即時修改屬性、新增/刪除 `GameObject`，並將 `Scene` 序列化為 JSON 格式存檔/讀檔。
- **Phase 3（Scripting、多後端與獨立打包上架）**：
  - 加入元件腳本系統（C++ 熱重載或嵌入式腳本語言）。
  - Windows DX12 與 macOS Metal 桌面後端完成並穩定後，再評估 Android Vulkan、iOS Metal 與 WebGPU/WebGL；新增平台時搭配 platform lifecycle adapter 與 shader pipeline，不把桌面 Metal 實作直接當成手機完成。
  - 實作「Export / Build Standalone」功能，將 `FcEngine` Runtime 與打包後的場景/資產輸出為可獨立執行上架的桌面、手機或網頁應用程式。
- **Phase 4（AI-Native 編輯器核心）**：基於 Phase 2 的 JSON 場景模型與命令系統，內建 AI Assistant 面板與 **MCP (Model Context Protocol) Server**，讓外部或內建 AI 能直接透過自然語言生成場景物件、調整材質與燈光、自動生成行為腳本並即時在編輯器中預覽執行。
