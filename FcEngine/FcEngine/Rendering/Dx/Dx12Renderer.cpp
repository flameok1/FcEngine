#include "Dx12Renderer.h"
#include <imgui.h>
#include <imgui_impl_dx12.h>
#include <algorithm>
#include <cstring>
#include <filesystem>
#include <cstdio>

using namespace DirectX;

namespace
{
    std::wstring GetExecutableDirectory()
    {
        wchar_t modulePath[MAX_PATH];
        GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
        std::wstring path(modulePath);
        const size_t separator = path.find_last_of(L"\\/");
        if (separator != std::wstring::npos)
        {
            path.resize(separator + 1);
        }
        else
        {
            path.clear();
        }
        return path;
    }

    HRESULT ReadShaderFile(const wchar_t* fileName, std::vector<char>& bytes)
    {
        const std::wstring fullPath = GetExecutableDirectory() + fileName;
        FILE* file = nullptr;
        if (_wfopen_s(&file, fullPath.c_str(), L"rb") != 0 || file == nullptr)
        {
            return E_FAIL;
        }

        fseek(file, 0, SEEK_END);
        const long size = ftell(file);
        fseek(file, 0, SEEK_SET);
        if (size < 0)
        {
            fclose(file);
            return E_FAIL;
        }

        bytes.resize(static_cast<size_t>(size));
        if (size > 0 && fread(bytes.data(), 1, bytes.size(), file) != bytes.size())
        {
            fclose(file);
            return E_FAIL;
        }
        fclose(file);
        return S_OK;
    }

    std::string WideToUtf8(const wchar_t* text)
    {
        if (!text || *text == L'\0')
        {
            return {};
        }
        const int sizeNeeded = WideCharToMultiByte(CP_UTF8, 0, text, -1, nullptr, 0, nullptr, nullptr);
        if (sizeNeeded <= 1)
        {
            return {};
        }
        std::string result(static_cast<size_t>(sizeNeeded), '\0');
        WideCharToMultiByte(CP_UTF8, 0, text, -1, result.data(), sizeNeeded, nullptr, nullptr);
        result.resize(static_cast<size_t>(sizeNeeded - 1));
        return result;
    }
}

namespace FcEngine::Rendering::Dx12
{
    using namespace FcEngine::Core;

    Dx12Renderer::Dx12Renderer()
        : DxCoreBase(1280, 800, L"DX12 Render Scene", nullptr)
    {
        m_capabilities.backendName = "DirectX 12";
    }

    Dx12Renderer::~Dx12Renderer()
    {
        Shutdown();
    }

    bool Dx12Renderer::Initialize(void* nativeWindowHandle, uint32_t width, uint32_t height)
    {
        _hWnd = static_cast<HWND>(nativeWindowHandle);
        _width = (std::max)(width, 1u);
        _height = (std::max)(height, 1u);
        _aspectRatio = static_cast<float>(_width) / static_cast<float>(_height);

        try
        {
            InitDevice();
            CreateDescriptorHeaps();
            CreateSwapChainRenderTargetViews();
            InitPipelineAndModels();
            CreateViewportResources(_width, _height);
            return true;
        }
        catch (...)
        {
            Shutdown();
            return false;
        }
    }

    void Dx12Renderer::Shutdown()
    {
        WaitForGpu();

        if (m_mappedLightConstants != nullptr && m_lightConstantsBuffer)
        {
            m_lightConstantsBuffer->Unmap(0, nullptr);
            m_mappedLightConstants = nullptr;
        }

        ShutdownImGuiBackend();

        m_models.clear();
        m_depthStencil.Reset();
        m_viewportColorTexture.Reset();
        m_lightConstantsBuffer.Reset();
        m_pipelineState.Reset();
        m_sceneRootSignature.Reset();
        m_srvHeap.Reset();
        m_dsvHeap.Reset();
        _rtvHeap.Reset();

        for (UINT i = 0; i < FrameCount; ++i)
        {
            _renderTargets[i].Reset();
            _commandAllocators[i].Reset();
        }

        m_commandList.Reset();
        m_fence.Reset();
        _swapChain.Reset();
        _commandQueue.Reset();
        _device.Reset();

        if (m_fenceEvent)
        {
            CloseHandle(m_fenceEvent);
            m_fenceEvent = nullptr;
        }
    }

    void Dx12Renderer::InitDevice()
    {
        UINT dxgiFactoryFlags = 0;
#if defined(_DEBUG)
        {
            ComPtr<ID3D12Debug> debugController;
            if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(&debugController))))
            {
                debugController->EnableDebugLayer();
                dxgiFactoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
            }
        }
#endif

        ComPtr<IDXGIFactory4> factory;
        ThrowIfFailed(CreateDXGIFactory2(dxgiFactoryFlags, IID_PPV_ARGS(&factory)));

        if (_useWarpDevice)
        {
            ComPtr<IDXGIAdapter> warpAdapter;
            ThrowIfFailed(factory->EnumWarpAdapter(IID_PPV_ARGS(&warpAdapter)));
            ThrowIfFailed(D3D12CreateDevice(warpAdapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&_device)));
            m_capabilities.deviceName = "Microsoft Basic Render Driver (WARP)";
        }
        else
        {
            ComPtr<IDXGIAdapter1> hardwareAdapter;
            GetHardwareAdapter(factory.Get(), &hardwareAdapter, true);
            if (!hardwareAdapter)
            {
                ThrowIfFailed(E_NOINTERFACE);
            }
            DXGI_ADAPTER_DESC1 desc = {};
            ThrowIfFailed(hardwareAdapter->GetDesc1(&desc));
            m_capabilities.deviceName = WideToUtf8(desc.Description);
            ThrowIfFailed(D3D12CreateDevice(hardwareAdapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&_device)));
        }

        // Probe DXR capability for RenderSettings / Capabilities reporting
        m_capabilities.supportsRayTracing = false;
        ComPtr<ID3D12Device5> dxrDevice;
        if (SUCCEEDED(_device.As(&dxrDevice)))
        {
            D3D12_FEATURE_DATA_D3D12_OPTIONS5 options5 = {};
            if (SUCCEEDED(dxrDevice->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS5, &options5, sizeof(options5))))
            {
                m_capabilities.supportsRayTracing = (options5.RaytracingTier >= D3D12_RAYTRACING_TIER_1_0);
            }
        }

        D3D12_COMMAND_QUEUE_DESC queueDesc = {};
        queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
        queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        ThrowIfFailed(_device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&_commandQueue)));

        DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};
        swapChainDesc.BufferCount = FrameCount;
        swapChainDesc.Width = _width;
        swapChainDesc.Height = _height;
        swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        swapChainDesc.SampleDesc.Count = 1;

        ComPtr<IDXGISwapChain1> swapChain;
        ThrowIfFailed(factory->CreateSwapChainForHwnd(
            _commandQueue.Get(),
            _hWnd,
            &swapChainDesc,
            nullptr,
            nullptr,
            &swapChain));
        ThrowIfFailed(factory->MakeWindowAssociation(_hWnd, DXGI_MWA_NO_ALT_ENTER));
        ThrowIfFailed(swapChain.As(&_swapChain));
        _frameIndex = _swapChain->GetCurrentBackBufferIndex();

        for (UINT n = 0; n < FrameCount; ++n)
        {
            ThrowIfFailed(_device->CreateCommandAllocator(
                D3D12_COMMAND_LIST_TYPE_DIRECT,
                IID_PPV_ARGS(&_commandAllocators[n])));
        }
        ThrowIfFailed(_device->CreateCommandList(
            0,
            D3D12_COMMAND_LIST_TYPE_DIRECT,
            _commandAllocators[_frameIndex].Get(),
            nullptr,
            IID_PPV_ARGS(&m_commandList)));
        ThrowIfFailed(m_commandList->Close());

        ThrowIfFailed(_device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence)));
        m_fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        if (m_fenceEvent == nullptr)
        {
            ThrowIfFailed(HRESULT_FROM_WIN32(GetLastError()));
        }
    }

    void Dx12Renderer::CreateDescriptorHeaps()
    {
        // RTV Heap: SwapChain backbuffers [0..FrameCount-1] + Offscreen viewport [FrameCount]
        D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
        rtvHeapDesc.NumDescriptors = FrameCount + 1;
        rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        ThrowIfFailed(_device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&_rtvHeap)));
        _rtvDescriptorSize = _device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

        // DSV Heap: Offscreen viewport depth stencil
        D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
        dsvHeapDesc.NumDescriptors = 1;
        dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
        dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        ThrowIfFailed(_device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&m_dsvHeap)));

        // Shader-visible CBV/SRV/UAV Heap: [0] Viewport SRV, [1] Viewport UAV, [2..15] reserved, [16..63] ImGui
        D3D12_DESCRIPTOR_HEAP_DESC srvHeapDesc = {};
        srvHeapDesc.NumDescriptors = kTotalSrvDescriptors;
        srvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        srvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        ThrowIfFailed(_device->CreateDescriptorHeap(&srvHeapDesc, IID_PPV_ARGS(&m_srvHeap)));
        m_srvDescriptorSize = _device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        m_nextSrvIndex = kImGuiSrvStartIndex;
        m_freeSrvIndices.clear();
    }

    void Dx12Renderer::CreateSwapChainRenderTargetViews()
    {
        CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(_rtvHeap->GetCPUDescriptorHandleForHeapStart());
        for (UINT n = 0; n < FrameCount; ++n)
        {
            ThrowIfFailed(_swapChain->GetBuffer(n, IID_PPV_ARGS(&_renderTargets[n])));
            _device->CreateRenderTargetView(_renderTargets[n].Get(), nullptr, rtvHandle);
            rtvHandle.Offset(1, _rtvDescriptorSize);
        }
    }

    void Dx12Renderer::CreateUploadBuffer(const void* data, UINT size, ComPtr<ID3D12Resource>& buffer)
    {
        D3D12_HEAP_PROPERTIES heapProperties = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
        D3D12_RESOURCE_DESC resourceDesc = CD3DX12_RESOURCE_DESC::Buffer(size);
        ThrowIfFailed(_device->CreateCommittedResource(
            &heapProperties,
            D3D12_HEAP_FLAG_NONE,
            &resourceDesc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&buffer)));

        void* mappedData = nullptr;
        D3D12_RANGE readRange = {};
        ThrowIfFailed(buffer->Map(0, &readRange, &mappedData));
        memcpy(mappedData, data, size);
        buffer->Unmap(0, nullptr);
    }

    void Dx12Renderer::UploadMesh(const Core::MeshData& mesh, Dx12Model& outModel)
    {
        if (mesh.vertices.empty())
        {
            ThrowIfFailed(E_INVALIDARG);
        }
        outModel.vertexCount = static_cast<UINT>(mesh.vertices.size());
        const UINT bufferSize = static_cast<UINT>(mesh.vertices.size() * sizeof(SceneVertex));
        CreateUploadBuffer(mesh.vertices.data(), bufferSize, outModel.vertexBuffer);
        outModel.vertexBufferView.BufferLocation = outModel.vertexBuffer->GetGPUVirtualAddress();
        outModel.vertexBufferView.StrideInBytes = sizeof(SceneVertex);
        outModel.vertexBufferView.SizeInBytes = bufferSize;
    }

    void Dx12Renderer::InitPipelineAndModels()
    {
        D3D12_HEAP_PROPERTIES lightHeapProperties = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
        D3D12_RESOURCE_DESC lightBufferDesc = CD3DX12_RESOURCE_DESC::Buffer(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        ThrowIfFailed(_device->CreateCommittedResource(
            &lightHeapProperties,
            D3D12_HEAP_FLAG_NONE,
            &lightBufferDesc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&m_lightConstantsBuffer)));

        D3D12_RANGE noReadRange = {};
        ThrowIfFailed(m_lightConstantsBuffer->Map(
            0,
            &noReadRange,
            reinterpret_cast<void**>(&m_mappedLightConstants)));
        *m_mappedLightConstants = {};

        D3D12_ROOT_PARAMETER rootParameters[2] = {};
        rootParameters[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        rootParameters[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
        rootParameters[0].Constants = { 0, 0, 60 };
        rootParameters[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
        rootParameters[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        rootParameters[1].Descriptor = { 1, 0 };

        CD3DX12_ROOT_SIGNATURE_DESC rootSignatureDesc;
        rootSignatureDesc.Init(_countof(rootParameters), rootParameters, 0, nullptr, D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT);

        ComPtr<ID3DBlob> signature;
        ThrowIfFailed(D3D12SerializeRootSignature(
            &rootSignatureDesc,
            D3D_ROOT_SIGNATURE_VERSION_1,
            &signature,
            nullptr));
        ThrowIfFailed(_device->CreateRootSignature(
            0,
            signature->GetBufferPointer(),
            signature->GetBufferSize(),
            IID_PPV_ARGS(&m_sceneRootSignature)));

        std::vector<char> vertexShader;
        std::vector<char> pixelShader;
        ThrowIfFailed(ReadShaderFile(L"Assets\\Cso\\scene_vs.cso", vertexShader));
        ThrowIfFailed(ReadShaderFile(L"Assets\\Cso\\scene_ps.cso", pixelShader));

        D3D12_INPUT_ELEMENT_DESC inputElements[] =
        {
            { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
            { "NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 28, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
        };

        D3D12_GRAPHICS_PIPELINE_STATE_DESC pipelineDesc = {};
        pipelineDesc.InputLayout = { inputElements, _countof(inputElements) };
        pipelineDesc.pRootSignature = m_sceneRootSignature.Get();
        pipelineDesc.VS = { vertexShader.data(), vertexShader.size() };
        pipelineDesc.PS = { pixelShader.data(), pixelShader.size() };
        pipelineDesc.RasterizerState = CD3DX12_RASTERIZER_DESC(D3D12_DEFAULT);
        pipelineDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        pipelineDesc.BlendState = CD3DX12_BLEND_DESC(D3D12_DEFAULT);
        pipelineDesc.DepthStencilState = CD3DX12_DEPTH_STENCIL_DESC(D3D12_DEFAULT);
        pipelineDesc.SampleMask = UINT_MAX;
        pipelineDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        pipelineDesc.NumRenderTargets = 1;
        pipelineDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;
        pipelineDesc.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        pipelineDesc.SampleDesc.Count = 1;
        ThrowIfFailed(_device->CreateGraphicsPipelineState(&pipelineDesc, IID_PPV_ARGS(&m_pipelineState)));

        m_models.resize(static_cast<size_t>(ModelId::Count));

        MeshData cubeMesh;
        const std::wstring cubePath = GetExecutableDirectory() + L"Assets\\Models\\cube.obj";
        if (!LoadObjMesh(std::filesystem::path(cubePath).string(), { 1.0f, 1.0f, 1.0f, 1.0f }, cubeMesh))
        {
            ThrowIfFailed(HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND));
        }

        UploadMesh(cubeMesh, m_models[static_cast<size_t>(ModelId::Cube)]);
        UploadMesh(CreateSphereMesh(), m_models[static_cast<size_t>(ModelId::Sphere)]);
        UploadMesh(CreateCylinderMesh(), m_models[static_cast<size_t>(ModelId::Cylinder)]);
        UploadMesh(CreateTorusMesh(), m_models[static_cast<size_t>(ModelId::Torus)]);
        UploadMesh(CreateFloorMesh(), m_models[static_cast<size_t>(ModelId::Floor)]);
    }

    void Dx12Renderer::CreateDepthStencilResources(uint32_t width, uint32_t height)
    {
        D3D12_CLEAR_VALUE depthClearValue = {};
        depthClearValue.Format = DXGI_FORMAT_D32_FLOAT;
        depthClearValue.DepthStencil.Depth = 1.0f;
        depthClearValue.DepthStencil.Stencil = 0;

        D3D12_HEAP_PROPERTIES depthHeapProperties = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
        D3D12_RESOURCE_DESC depthResourceDesc = CD3DX12_RESOURCE_DESC::Tex2D(
            DXGI_FORMAT_D32_FLOAT,
            width,
            height,
            1,
            0,
            1,
            0,
            D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL);
        ThrowIfFailed(_device->CreateCommittedResource(
            &depthHeapProperties,
            D3D12_HEAP_FLAG_NONE,
            &depthResourceDesc,
            D3D12_RESOURCE_STATE_DEPTH_WRITE,
            &depthClearValue,
            IID_PPV_ARGS(&m_depthStencil)));
        _device->CreateDepthStencilView(
            m_depthStencil.Get(),
            nullptr,
            m_dsvHeap->GetCPUDescriptorHandleForHeapStart());
    }

    void Dx12Renderer::CreateViewportResources(uint32_t width, uint32_t height)
    {
        width = (std::max)(width, 1u);
        height = (std::max)(height, 1u);
        if (m_viewportColorTexture && width == m_viewportWidth && height == m_viewportHeight)
        {
            return;
        }

        WaitForGpu();

        m_viewportColorTexture.Reset();
        m_depthStencil.Reset();

        m_viewportWidth = width;
        m_viewportHeight = height;
        ++m_viewportGeneration;

        D3D12_CLEAR_VALUE clearValue = {};
        clearValue.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        clearValue.Color[0] = 0.08f;
        clearValue.Color[1] = 0.10f;
        clearValue.Color[2] = 0.14f;
        clearValue.Color[3] = 1.0f;

        D3D12_HEAP_PROPERTIES heapProps = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_DEFAULT);
        D3D12_RESOURCE_DESC texDesc = CD3DX12_RESOURCE_DESC::Tex2D(
            DXGI_FORMAT_R8G8B8A8_UNORM,
            width,
            height,
            1,
            1,
            1,
            0,
            D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET | D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS);

        m_viewportResourceState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        ThrowIfFailed(_device->CreateCommittedResource(
            &heapProps,
            D3D12_HEAP_FLAG_NONE,
            &texDesc,
            m_viewportResourceState,
            &clearValue,
            IID_PPV_ARGS(&m_viewportColorTexture)));

        // Offscreen RTV at slot FrameCount
        CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(
            _rtvHeap->GetCPUDescriptorHandleForHeapStart(),
            FrameCount,
            _rtvDescriptorSize);
        _device->CreateRenderTargetView(m_viewportColorTexture.Get(), nullptr, rtvHandle);

        // Offscreen SRV for ImGui::Image
        D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
        srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        srvDesc.Texture2D.MipLevels = 1;
        CD3DX12_CPU_DESCRIPTOR_HANDLE srvHandle(
            m_srvHeap->GetCPUDescriptorHandleForHeapStart(),
            kViewportSrvIndex,
            m_srvDescriptorSize);
        _device->CreateShaderResourceView(m_viewportColorTexture.Get(), &srvDesc, srvHandle);

        // Offscreen UAV for DXR output
        D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc = {};
        uavDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
        CD3DX12_CPU_DESCRIPTOR_HANDLE uavHandle(
            m_srvHeap->GetCPUDescriptorHandleForHeapStart(),
            kViewportUavIndex,
            m_srvDescriptorSize);
        _device->CreateUnorderedAccessView(m_viewportColorTexture.Get(), nullptr, &uavDesc, uavHandle);

        CreateDepthStencilResources(width, height);
    }

    void Dx12Renderer::WaitForGpu()
    {
        if (!_commandQueue || !m_fence || !m_fenceEvent)
        {
            return;
        }
        const UINT64 fenceValue = ++m_fenceValue;
        ThrowIfFailed(_commandQueue->Signal(m_fence.Get(), fenceValue));
        if (m_fence->GetCompletedValue() < fenceValue)
        {
            ThrowIfFailed(m_fence->SetEventOnCompletion(fenceValue, m_fenceEvent));
            WaitForSingleObject(m_fenceEvent, INFINITE);
        }
    }

    void Dx12Renderer::ResizeSwapChain(uint32_t width, uint32_t height)
    {
        if (!_swapChain || width == 0 || height == 0 || (width == _width && height == _height))
        {
            return;
        }

        WaitForGpu();

        for (UINT i = 0; i < FrameCount; ++i)
        {
            _renderTargets[i].Reset();
            m_frameFenceValues[i] = 0;
        }

        ThrowIfFailed(_swapChain->ResizeBuffers(FrameCount, width, height, DXGI_FORMAT_R8G8B8A8_UNORM, 0));

        _width = width;
        _height = height;
        _aspectRatio = static_cast<float>(width) / static_cast<float>(height);
        _frameIndex = _swapChain->GetCurrentBackBufferIndex();
        CreateSwapChainRenderTargetViews();
    }

    void Dx12Renderer::Resize(uint32_t width, uint32_t height)
    {
        if (width == 0 || height == 0)
        {
            return;
        }
        ResizeSwapChain(width, height);
    }

    void Dx12Renderer::ResizeViewport(uint32_t width, uint32_t height)
    {
        if (!_device || width == 0 || height == 0)
        {
            return;
        }
        CreateViewportResources(width, height);
    }

    void Dx12Renderer::TransitionViewportResource(D3D12_RESOURCE_STATES targetState)
    {
        if (m_viewportResourceState == targetState)
        {
            return;
        }
        CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            m_viewportColorTexture.Get(),
            m_viewportResourceState,
            targetState);
        m_commandList->ResourceBarrier(1, &barrier);
        m_viewportResourceState = targetState;
    }

    void Dx12Renderer::BeginFrame()
    {
        if (m_fence->GetCompletedValue() < m_frameFenceValues[_frameIndex])
        {
            ThrowIfFailed(m_fence->SetEventOnCompletion(m_frameFenceValues[_frameIndex], m_fenceEvent));
            WaitForSingleObject(m_fenceEvent, INFINITE);
        }

        ThrowIfFailed(_commandAllocators[_frameIndex]->Reset());
        ThrowIfFailed(m_commandList->Reset(_commandAllocators[_frameIndex].Get(), nullptr));
        m_frameOpen = true;
    }

    void Dx12Renderer::RenderScene(
        const Core::Scene& scene,
        const Core::Camera& camera,
        const RenderSettings& settings,
        float elapsedSeconds)
    {
        (void)settings;
        if (!m_frameOpen || !m_viewportColorTexture)
        {
            return;
        }

        if (m_mappedLightConstants)
        {
            std::vector<PointLight> pointLights;
            scene.CollectPointLights(pointLights, elapsedSeconds);
            *m_mappedLightConstants = {};
            m_mappedLightConstants->keyLightDirectionIntensity = XMFLOAT4(scene.keyLightDirectionIntensity.x, scene.keyLightDirectionIntensity.y, scene.keyLightDirectionIntensity.z, scene.keyLightDirectionIntensity.w);
            m_mappedLightConstants->keyLightColor = XMFLOAT4(scene.keyLightColor.x, scene.keyLightColor.y, scene.keyLightColor.z, scene.keyLightColor.w);
            m_mappedLightConstants->fillLightDirectionIntensity = XMFLOAT4(scene.fillLightDirectionIntensity.x, scene.fillLightDirectionIntensity.y, scene.fillLightDirectionIntensity.z, scene.fillLightDirectionIntensity.w);
            m_mappedLightConstants->fillLightColor = XMFLOAT4(scene.fillLightColor.x, scene.fillLightColor.y, scene.fillLightColor.z, scene.fillLightColor.w);
            const size_t lightCount = (std::min)(pointLights.size(), static_cast<size_t>(3));
            for (size_t i = 0; i < lightCount; ++i)
            {
                const PointLight& light = pointLights[i];
                m_mappedLightConstants->pointLightPositionIntensity[i] =
                    XMFLOAT4(light.position.x, light.position.y, light.position.z, light.intensity);
                m_mappedLightConstants->pointLightColorRadius[i] =
                    XMFLOAT4(light.color.x, light.color.y, light.color.z, light.radius);
            }
        }

        TransitionViewportResource(D3D12_RESOURCE_STATE_RENDER_TARGET);

        CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(
            _rtvHeap->GetCPUDescriptorHandleForHeapStart(),
            FrameCount,
            _rtvDescriptorSize);
        D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = m_dsvHeap->GetCPUDescriptorHandleForHeapStart();

        const float clearColor[] = { 0.08f, 0.10f, 0.14f, 1.0f };
        m_commandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);
        m_commandList->ClearDepthStencilView(dsvHandle, D3D12_CLEAR_FLAG_DEPTH, 1.0f, 0, 0, nullptr);

        const CD3DX12_VIEWPORT viewport(0.0f, 0.0f, static_cast<float>(m_viewportWidth), static_cast<float>(m_viewportHeight));
        const CD3DX12_RECT scissorRect(0, 0, static_cast<LONG>(m_viewportWidth), static_cast<LONG>(m_viewportHeight));
        m_commandList->RSSetViewports(1, &viewport);
        m_commandList->RSSetScissorRects(1, &scissorRect);
        m_commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, &dsvHandle);

        m_commandList->SetGraphicsRootSignature(m_sceneRootSignature.Get());
        m_commandList->SetGraphicsRootConstantBufferView(1, m_lightConstantsBuffer->GetGPUVirtualAddress());
        m_commandList->SetPipelineState(m_pipelineState.Get());
        m_commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);

        const float viewportAspect = static_cast<float>(m_viewportWidth) / static_cast<float>(m_viewportHeight);
        auto ToDxMatrix = [](const FMath::Matrix4& value) { XMFLOAT4X4 m; std::memcpy(&m, value.m.data(), sizeof(m)); return XMLoadFloat4x4(&m); };
        const XMMATRIX view = ToDxMatrix(camera.GetViewMatrix());
        const XMMATRIX projection = ToDxMatrix(camera.GetProjectionMatrix(viewportAspect));

        RenderQueue renderQueue;
        scene.Render(renderQueue, elapsedSeconds);
        renderQueue.SortForBatching();

        UINT previousModelIndex = static_cast<UINT>(ModelId::Count);
        for (const RenderItem& item : renderQueue.items)
        {
            const UINT modelIndex = static_cast<UINT>(item.model);
            Dx12Model& model = m_models[modelIndex];
            if (modelIndex != previousModelIndex)
            {
                m_commandList->IASetVertexBuffers(0, 1, &model.vertexBufferView);
                previousModelIndex = modelIndex;
            }

            const XMMATRIX world = ToDxMatrix(item.world);
            XMFLOAT4X4 worldViewProjection;
            XMStoreFloat4x4(&worldViewProjection, XMMatrixTranspose(world * view * projection));
            XMFLOAT4X4 worldMatrix;
            XMStoreFloat4x4(&worldMatrix, XMMatrixTranspose(world));
            XMFLOAT4X4 normalMatrix;
            XMStoreFloat4x4(&normalMatrix, XMMatrixInverse(nullptr, world));

            struct SceneConstants
            {
                XMFLOAT4X4 worldViewProjection;
                XMFLOAT4X4 world;
                XMFLOAT4X4 normalWorld;
                XMFLOAT4 cameraPosition;
                XMFLOAT4 tint;
                XMFLOAT4 material;
            } constants =
            {
                worldViewProjection,
                worldMatrix,
                normalMatrix,
                XMFLOAT4(camera.position.x, camera.position.y, camera.position.z, 1.0f),
                XMFLOAT4(item.tint.x, item.tint.y, item.tint.z, item.tint.w),
                XMFLOAT4(item.material.x, item.material.y, item.material.z, item.material.w)
            };
            m_commandList->SetGraphicsRoot32BitConstants(0, 60, &constants, 0);
            m_commandList->DrawInstanced(model.vertexCount, 1, 0, 0);
        }

        // Transition offscreen target to SRV so ImGui can sample it
        TransitionViewportResource(D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    }

    void Dx12Renderer::RenderUI(ImDrawData* drawData)
    {
        if (!m_frameOpen)
        {
            return;
        }

        CD3DX12_RESOURCE_BARRIER toRenderTarget = CD3DX12_RESOURCE_BARRIER::Transition(
            _renderTargets[_frameIndex].Get(),
            D3D12_RESOURCE_STATE_PRESENT,
            D3D12_RESOURCE_STATE_RENDER_TARGET);
        m_commandList->ResourceBarrier(1, &toRenderTarget);

        CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(
            _rtvHeap->GetCPUDescriptorHandleForHeapStart(),
            _frameIndex,
            _rtvDescriptorSize);
        const float clearColor[] = { 0.06f, 0.07f, 0.09f, 1.0f };
        m_commandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);

        const CD3DX12_VIEWPORT viewport(0.0f, 0.0f, static_cast<float>(_width), static_cast<float>(_height));
        const CD3DX12_RECT scissorRect(0, 0, static_cast<LONG>(_width), static_cast<LONG>(_height));
        m_commandList->RSSetViewports(1, &viewport);
        m_commandList->RSSetScissorRects(1, &scissorRect);
        m_commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);

        if (m_imguiBackendInitialized && drawData != nullptr)
        {
            ID3D12DescriptorHeap* descriptorHeaps[] = { m_srvHeap.Get() };
            m_commandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);
            ImGui_ImplDX12_RenderDrawData(drawData, m_commandList.Get());
        }

        CD3DX12_RESOURCE_BARRIER toPresent = CD3DX12_RESOURCE_BARRIER::Transition(
            _renderTargets[_frameIndex].Get(),
            D3D12_RESOURCE_STATE_RENDER_TARGET,
            D3D12_RESOURCE_STATE_PRESENT);
        m_commandList->ResourceBarrier(1, &toPresent);
    }

    void Dx12Renderer::EndFrame()
    {
        if (!m_frameOpen)
        {
            return;
        }
        m_frameOpen = false;

        ThrowIfFailed(m_commandList->Close());
        ID3D12CommandList* commandLists[] = { m_commandList.Get() };
        _commandQueue->ExecuteCommandLists(_countof(commandLists), commandLists);

        const UINT64 fenceValue = ++m_fenceValue;
        ThrowIfFailed(_commandQueue->Signal(m_fence.Get(), fenceValue));
        m_frameFenceValues[_frameIndex] = fenceValue;

        ThrowIfFailed(_swapChain->Present(1, 0));
        _frameIndex = _swapChain->GetCurrentBackBufferIndex();
    }

    ViewportImageHandle Dx12Renderer::GetViewportTextureHandle() const
    {
        if (!m_srvHeap || !m_viewportColorTexture)
        {
            return {};
        }
        CD3DX12_GPU_DESCRIPTOR_HANDLE gpuHandle(
            m_srvHeap->GetGPUDescriptorHandleForHeapStart(),
            kViewportSrvIndex,
            m_srvDescriptorSize);
        return { static_cast<uintptr_t>(gpuHandle.ptr), m_viewportGeneration };
    }

    bool Dx12Renderer::InitImGuiBackend()
    {
        if (m_imguiBackendInitialized)
        {
            return true;
        }
        if (!_device || !_commandQueue || !m_srvHeap)
        {
            return false;
        }

        ImGui_ImplDX12_InitInfo initInfo = {};
        initInfo.Device = _device.Get();
        initInfo.CommandQueue = _commandQueue.Get();
        initInfo.NumFramesInFlight = FrameCount;
        initInfo.RTVFormat = DXGI_FORMAT_R8G8B8A8_UNORM;
        initInfo.DSVFormat = DXGI_FORMAT_D32_FLOAT;
        initInfo.SrvDescriptorHeap = m_srvHeap.Get();
        initInfo.UserData = this;
        initInfo.SrvDescriptorAllocFn = [](
            ImGui_ImplDX12_InitInfo* info,
            D3D12_CPU_DESCRIPTOR_HANDLE* outCpuDescHandle,
            D3D12_GPU_DESCRIPTOR_HANDLE* outGpuDescHandle)
        {
            auto* core = static_cast<Dx12Renderer*>(info->UserData);
            UINT index = 0;
            if (!core->m_freeSrvIndices.empty())
            {
                index = core->m_freeSrvIndices.back();
                core->m_freeSrvIndices.pop_back();
            }
            else
            {
                index = core->m_nextSrvIndex++;
            }
            CD3DX12_CPU_DESCRIPTOR_HANDLE cpuHandle(
                core->m_srvHeap->GetCPUDescriptorHandleForHeapStart(),
                static_cast<INT>(index),
                core->m_srvDescriptorSize);
            CD3DX12_GPU_DESCRIPTOR_HANDLE gpuHandle(
                core->m_srvHeap->GetGPUDescriptorHandleForHeapStart(),
                static_cast<INT>(index),
                core->m_srvDescriptorSize);
            *outCpuDescHandle = cpuHandle;
            *outGpuDescHandle = gpuHandle;
        };
        initInfo.SrvDescriptorFreeFn = [](
            ImGui_ImplDX12_InitInfo* info,
            D3D12_CPU_DESCRIPTOR_HANDLE cpuDescHandle,
            D3D12_GPU_DESCRIPTOR_HANDLE)
        {
            auto* core = static_cast<Dx12Renderer*>(info->UserData);
            const SIZE_T startPtr = core->m_srvHeap->GetCPUDescriptorHandleForHeapStart().ptr;
            if (cpuDescHandle.ptr >= startPtr && core->m_srvDescriptorSize > 0)
            {
                const UINT index = static_cast<UINT>((cpuDescHandle.ptr - startPtr) / core->m_srvDescriptorSize);
                if (index >= kImGuiSrvStartIndex)
                {
                    core->m_freeSrvIndices.push_back(index);
                }
            }
        };

        if (!ImGui_ImplDX12_Init(&initInfo))
        {
            return false;
        }

        m_imguiBackendInitialized = true;
        return true;
    }

    void Dx12Renderer::ShutdownImGuiBackend()
    {
        if (m_imguiBackendInitialized)
        {
            ImGui_ImplDX12_Shutdown();
            m_imguiBackendInitialized = false;
        }
    }

    void Dx12Renderer::NewFrameImGuiBackend()
    {
        if (m_imguiBackendInitialized)
        {
            ImGui_ImplDX12_NewFrame();
        }
    }

    _Use_decl_annotations_
    void Dx12Renderer::GetHardwareAdapter(
        IDXGIFactory1* pFactory,
        IDXGIAdapter1** ppAdapter,
        bool requestHighPerformanceAdapter)
    {
        *ppAdapter = nullptr;
        ComPtr<IDXGIAdapter1> adapter;
        ComPtr<IDXGIFactory6> factory6;
        if (SUCCEEDED(pFactory->QueryInterface(IID_PPV_ARGS(&factory6))))
        {
            for (UINT adapterIndex = 0;
                SUCCEEDED(factory6->EnumAdapterByGpuPreference(
                    adapterIndex,
                    requestHighPerformanceAdapter ? DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE : DXGI_GPU_PREFERENCE_UNSPECIFIED,
                    IID_PPV_ARGS(&adapter)));
                ++adapterIndex)
            {
                DXGI_ADAPTER_DESC1 desc;
                adapter->GetDesc1(&desc);
                if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
                {
                    continue;
                }
                if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, _uuidof(ID3D12Device), nullptr)))
                {
                    break;
                }
            }
        }
        if (adapter.Get() == nullptr)
        {
            for (UINT adapterIndex = 0;
                SUCCEEDED(pFactory->EnumAdapters1(adapterIndex, &adapter));
                ++adapterIndex)
            {
                DXGI_ADAPTER_DESC1 desc;
                adapter->GetDesc1(&desc);
                if (desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)
                {
                    continue;
                }
                if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, _uuidof(ID3D12Device), nullptr)))
                {
                    break;
                }
            }
        }
        *ppAdapter = adapter.Detach();
    }
}
