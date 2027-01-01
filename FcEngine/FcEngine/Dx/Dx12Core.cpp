#include "Dx12Core.h"
#include <imgui.h>
#include <imgui_impl_win32.h>
#include <imgui_impl_dx12.h>
#include <windows.h>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <vector>

using namespace DirectX;

namespace
{
    struct SceneVertex
    {
        XMFLOAT3 position;
        XMFLOAT4 color;
        XMFLOAT3 normal;
    };

    HRESULT ReadShaderFile(const wchar_t* fileName, std::vector<char>& bytes)
    {
        wchar_t modulePath[MAX_PATH];
        GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
        std::wstring fullPath(modulePath);
        const size_t separator = fullPath.find_last_of(L"\\/");
        if (separator != std::wstring::npos)
        {
            fullPath.resize(separator + 1);
        }
        else
        {
            fullPath.clear();
        }
        fullPath += fileName;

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
}

namespace FDX
{
    Dx12Core::Dx12Core(UINT width, UINT height, std::wstring name, HWND wnd)
        : DxCoreBase(width, height, name, wnd),
          m_fenceValue(0),
          m_fenceEvent(nullptr)
    {
    }

    HRESULT Dx12Core::InitDevice()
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
        HRESULT hr;
        if (FAILED(hr = CreateDXGIFactory2(dxgiFactoryFlags, IID_PPV_ARGS(&factory))))
        {
            return hr;
        }

        if (_useWarpDevice)
        {
            ComPtr<IDXGIAdapter> warpAdapter;
            if (FAILED(hr = factory->EnumWarpAdapter(IID_PPV_ARGS(&warpAdapter))))
            {
                return hr;
            }
            if (FAILED(hr = D3D12CreateDevice(warpAdapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&_device))))
            {
                return hr;
            }
        }
        else
        {
            ComPtr<IDXGIAdapter1> hardwareAdapter;
            GetHardwareAdapter(factory.Get(), &hardwareAdapter, true);
            if (hardwareAdapter == nullptr)
            {
                return E_NOINTERFACE;
            }
            if (FAILED(hr = D3D12CreateDevice(hardwareAdapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&_device))))
            {
                return hr;
            }
        }

        D3D12_COMMAND_QUEUE_DESC queueDesc = {};
        queueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
        queueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;
        if (FAILED(hr = _device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&_commandQueue))))
        {
            return hr;
        }

        DXGI_SWAP_CHAIN_DESC1 swapChainDesc = {};
        swapChainDesc.BufferCount = FrameCount;
        swapChainDesc.Width = _width;
        swapChainDesc.Height = _height;
        swapChainDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
        swapChainDesc.SampleDesc.Count = 1;

        ComPtr<IDXGISwapChain1> swapChain;
        if (FAILED(hr = factory->CreateSwapChainForHwnd(
            _commandQueue.Get(),
            _hWnd,
            &swapChainDesc,
            nullptr,
            nullptr,
            &swapChain)))
        {
            return hr;
        }
        if (FAILED(hr = factory->MakeWindowAssociation(_hWnd, DXGI_MWA_NO_ALT_ENTER)))
        {
            return hr;
        }
        if (FAILED(hr = swapChain.As(&_swapChain)))
        {
            return hr;
        }
        _frameIndex = _swapChain->GetCurrentBackBufferIndex();

        D3D12_DESCRIPTOR_HEAP_DESC rtvHeapDesc = {};
        rtvHeapDesc.NumDescriptors = FrameCount;
        rtvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        rtvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        if (FAILED(hr = _device->CreateDescriptorHeap(&rtvHeapDesc, IID_PPV_ARGS(&_rtvHeap))))
        {
            return hr;
        }
        _rtvDescriptorSize = _device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

        CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(_rtvHeap->GetCPUDescriptorHandleForHeapStart());
        for (UINT n = 0; n < FrameCount; n++)
        {
            if (FAILED(hr = _swapChain->GetBuffer(n, IID_PPV_ARGS(&_renderTargets[n]))))
            {
                return hr;
            }
            _device->CreateRenderTargetView(_renderTargets[n].Get(), nullptr, rtvHandle);
            rtvHandle.Offset(1, _rtvDescriptorSize);
        }

        for (UINT n = 0; n < FrameCount; ++n)
        {
            if (FAILED(hr = _device->CreateCommandAllocator(
                D3D12_COMMAND_LIST_TYPE_DIRECT,
                IID_PPV_ARGS(&_commandAllocators[n]))))
            {
                return hr;
            }
        }
        if (FAILED(hr = _device->CreateCommandList(
            0,
            D3D12_COMMAND_LIST_TYPE_DIRECT,
            _commandAllocators[_frameIndex].Get(),
            nullptr,
            IID_PPV_ARGS(&m_commandList))))
        {
            return hr;
        }
        if (FAILED(hr = m_commandList->Close()))
        {
            return hr;
        }
        if (FAILED(hr = _device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&m_fence))))
        {
            return hr;
        }
        m_fenceEvent = CreateEvent(nullptr, FALSE, FALSE, nullptr);
        if (m_fenceEvent == nullptr)
        {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        return InitScene();
    }

    HRESULT Dx12Core::CreateUploadBuffer(const void* data, UINT size, ComPtr<ID3D12Resource>& buffer)
    {
        D3D12_HEAP_PROPERTIES heapProperties = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
        D3D12_RESOURCE_DESC resourceDesc = CD3DX12_RESOURCE_DESC::Buffer(size);
        HRESULT hr = _device->CreateCommittedResource(
            &heapProperties,
            D3D12_HEAP_FLAG_NONE,
            &resourceDesc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&buffer));
        if (FAILED(hr))
        {
            return hr;
        }

        void* mappedData = nullptr;
        D3D12_RANGE readRange = {};
        if (FAILED(hr = buffer->Map(0, &readRange, &mappedData)))
        {
            return hr;
        }
        memcpy(mappedData, data, size);
        buffer->Unmap(0, nullptr);
        return S_OK;
    }

    HRESULT Dx12Core::LoadObjModel(const wchar_t* fileName, const XMFLOAT4& color, Model& model)
    {
        std::wstring fullPath = GetExecutableDirectory() + L"Assets\\Models\\" + fileName;
        std::ifstream file(fullPath);
        if (!file)
        {
            return HRESULT_FROM_WIN32(ERROR_FILE_NOT_FOUND);
        }

        std::vector<XMFLOAT3> positions;
        std::vector<XMFLOAT3> facePositions;
        std::string line;
        while (std::getline(file, line))
        {
            std::istringstream stream(line);
            std::string prefix;
            stream >> prefix;
            if (prefix == "v")
            {
                float x, y, z;
                stream >> x >> y >> z;
                positions.push_back({ x, y, z });
            }
            else if (prefix == "f")
            {
                std::vector<UINT> indices;
                std::string faceIndex;
                while (stream >> faceIndex)
                {
                    const size_t slash = faceIndex.find('/');
                    const std::string positionIndex =
                        slash == std::string::npos ? faceIndex : faceIndex.substr(0, slash);
                    const int index = std::stoi(positionIndex);
                    indices.push_back(index > 0
                        ? static_cast<UINT>(index - 1)
                        : static_cast<UINT>(positions.size() + index));
                }
                if (indices.size() >= 3)
                {
                    for (size_t i = 1; i + 1 < indices.size(); ++i)
                    {
                        facePositions.push_back(positions[indices[0]]);
                        facePositions.push_back(positions[indices[i]]);
                        facePositions.push_back(positions[indices[i + 1]]);
                    }
                }
            }
        }

        std::vector<SceneVertex> vertices;
        vertices.reserve(facePositions.size());
        for (size_t i = 0; i + 2 < facePositions.size(); i += 3)
        {
            XMVECTOR a = XMLoadFloat3(&facePositions[i]);
            XMVECTOR b = XMLoadFloat3(&facePositions[i + 1]);
            XMVECTOR c = XMLoadFloat3(&facePositions[i + 2]);
            XMVECTOR faceNormal = XMVectorNegate(XMVector3Normalize(XMVector3Cross(
                XMVectorSubtract(b, a),
                XMVectorSubtract(c, a))));

            XMFLOAT3 faceNormalFloat;
            XMStoreFloat3(&faceNormalFloat, faceNormal);
            vertices.push_back({ facePositions[i], color, faceNormalFloat });
            vertices.push_back({ facePositions[i + 1], color, faceNormalFloat });
            vertices.push_back({ facePositions[i + 2], color, faceNormalFloat });
        }

        if (vertices.empty())
        {
            return E_FAIL;
        }

        model.vertexCount = static_cast<UINT>(vertices.size());
        if (FAILED(CreateUploadBuffer(
            vertices.data(),
            static_cast<UINT>(vertices.size() * sizeof(SceneVertex)),
            model.vertexBuffer)))
        {
            return E_FAIL;
        }

        model.vertexBufferView.BufferLocation = model.vertexBuffer->GetGPUVirtualAddress();
        model.vertexBufferView.StrideInBytes = sizeof(SceneVertex);
        model.vertexBufferView.SizeInBytes = static_cast<UINT>(vertices.size() * sizeof(SceneVertex));
        return S_OK;
    }

    HRESULT Dx12Core::CreateSphereModel(Model& model)
    {
        const UINT stacks = 24;
        const UINT slices = 48;
        const XMFLOAT4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
        std::vector<SceneVertex> vertices;
        vertices.reserve(stacks * slices * 6);

        auto MakeVertex = [&](float theta, float phi)
        {
            const float sinTheta = sinf(theta);
            XMFLOAT3 normal = { sinTheta * cosf(phi), cosf(theta), sinTheta * sinf(phi) };
            return SceneVertex{ normal, color, normal };
        };

        for (UINT stack = 0; stack < stacks; ++stack)
        {
            const float theta0 = XM_PI * static_cast<float>(stack) / stacks;
            const float theta1 = XM_PI * static_cast<float>(stack + 1) / stacks;
            for (UINT slice = 0; slice < slices; ++slice)
            {
                const float phi0 = XM_2PI * static_cast<float>(slice) / slices;
                const float phi1 = XM_2PI * static_cast<float>(slice + 1) / slices;
                const SceneVertex topLeft = MakeVertex(theta0, phi0);
                const SceneVertex bottomLeft = MakeVertex(theta1, phi0);
                const SceneVertex topRight = MakeVertex(theta0, phi1);
                const SceneVertex bottomRight = MakeVertex(theta1, phi1);
                vertices.insert(vertices.end(), { topLeft, bottomLeft, bottomRight, topLeft, bottomRight, topRight });
            }
        }

        model.vertexCount = static_cast<UINT>(vertices.size());
        const UINT bufferSize = static_cast<UINT>(vertices.size() * sizeof(SceneVertex));
        HRESULT hr = CreateUploadBuffer(vertices.data(), bufferSize, model.vertexBuffer);
        if (FAILED(hr))
        {
            return hr;
        }
        model.vertexBufferView.BufferLocation = model.vertexBuffer->GetGPUVirtualAddress();
        model.vertexBufferView.StrideInBytes = sizeof(SceneVertex);
        model.vertexBufferView.SizeInBytes = bufferSize;
        return S_OK;
    }

    HRESULT Dx12Core::CreateCylinderModel(Model& model)
    {
        const UINT slices = 48;
        const XMFLOAT4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
        std::vector<SceneVertex> vertices;
        vertices.reserve(slices * 12);

        auto MakeVertex = [&](float angle, float y, const XMFLOAT3& normal)
        {
            XMFLOAT3 position = { 0.5f * cosf(angle), y, 0.5f * sinf(angle) };
            return SceneVertex{ position, color, normal };
        };

        for (UINT slice = 0; slice < slices; ++slice)
        {
            const float angle0 = XM_2PI * static_cast<float>(slice) / slices;
            const float angle1 = XM_2PI * static_cast<float>(slice + 1) / slices;
            const XMFLOAT3 normal0 = { cosf(angle0), 0.0f, sinf(angle0) };
            const XMFLOAT3 normal1 = { cosf(angle1), 0.0f, sinf(angle1) };
            const SceneVertex bottom0 = MakeVertex(angle0, -0.5f, normal0);
            const SceneVertex top0 = MakeVertex(angle0, 0.5f, normal0);
            const SceneVertex bottom1 = MakeVertex(angle1, -0.5f, normal1);
            const SceneVertex top1 = MakeVertex(angle1, 0.5f, normal1);
            vertices.insert(vertices.end(), { bottom0, top0, top1, bottom0, top1, bottom1 });

            const SceneVertex bottomCenter = { { 0.0f, -0.5f, 0.0f }, color, { 0.0f, -1.0f, 0.0f } };
            vertices.insert(vertices.end(), { bottomCenter, bottom1, bottom0 });
            const SceneVertex topCenter = { { 0.0f, 0.5f, 0.0f }, color, { 0.0f, 1.0f, 0.0f } };
            vertices.insert(vertices.end(), { topCenter, top0, top1 });
        }

        model.vertexCount = static_cast<UINT>(vertices.size());
        const UINT bufferSize = static_cast<UINT>(vertices.size() * sizeof(SceneVertex));
        HRESULT hr = CreateUploadBuffer(vertices.data(), bufferSize, model.vertexBuffer);
        if (FAILED(hr))
        {
            return hr;
        }
        model.vertexBufferView.BufferLocation = model.vertexBuffer->GetGPUVirtualAddress();
        model.vertexBufferView.StrideInBytes = sizeof(SceneVertex);
        model.vertexBufferView.SizeInBytes = bufferSize;
        return S_OK;
    }

    HRESULT Dx12Core::CreateTorusModel(Model& model)
    {
        const UINT majorSegments = 48;
        const UINT minorSegments = 16;
        const float majorRadius = 0.72f;
        const float minorRadius = 0.20f;
        const XMFLOAT4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
        std::vector<SceneVertex> vertices;
        vertices.reserve(majorSegments * minorSegments * 6);

        auto MakeVertex = [&](float majorAngle, float minorAngle)
        {
            const float cosMajor = cosf(majorAngle);
            const float sinMajor = sinf(majorAngle);
            const float cosMinor = cosf(minorAngle);
            const float sinMinor = sinf(minorAngle);
            const XMFLOAT3 normal = { cosMinor * cosMajor, cosMinor * sinMajor, sinMinor };
            const XMFLOAT3 position = {
                (majorRadius + minorRadius * cosMinor) * cosMajor,
                (majorRadius + minorRadius * cosMinor) * sinMajor,
                minorRadius * sinMinor
            };
            return SceneVertex{ position, color, normal };
        };

        for (UINT major = 0; major < majorSegments; ++major)
        {
            const float major0 = XM_2PI * static_cast<float>(major) / majorSegments;
            const float major1 = XM_2PI * static_cast<float>(major + 1) / majorSegments;
            for (UINT minor = 0; minor < minorSegments; ++minor)
            {
                const float minor0 = XM_2PI * static_cast<float>(minor) / minorSegments;
                const float minor1 = XM_2PI * static_cast<float>(minor + 1) / minorSegments;
                const SceneVertex a = MakeVertex(major0, minor0);
                const SceneVertex b = MakeVertex(major1, minor0);
                const SceneVertex c = MakeVertex(major1, minor1);
                const SceneVertex d = MakeVertex(major0, minor1);
                vertices.insert(vertices.end(), { a, b, c, a, c, d });
            }
        }

        model.vertexCount = static_cast<UINT>(vertices.size());
        const UINT bufferSize = static_cast<UINT>(vertices.size() * sizeof(SceneVertex));
        HRESULT hr = CreateUploadBuffer(vertices.data(), bufferSize, model.vertexBuffer);
        if (FAILED(hr))
        {
            return hr;
        }
        model.vertexBufferView.BufferLocation = model.vertexBuffer->GetGPUVirtualAddress();
        model.vertexBufferView.StrideInBytes = sizeof(SceneVertex);
        model.vertexBufferView.SizeInBytes = bufferSize;
        return S_OK;
    }

    HRESULT Dx12Core::CreateDepthStencilResources(UINT width, UINT height)
    {
        HRESULT hr;
        if (!m_dsvHeap)
        {
            D3D12_DESCRIPTOR_HEAP_DESC dsvHeapDesc = {};
            dsvHeapDesc.NumDescriptors = 1;
            dsvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;
            dsvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
            if (FAILED(hr = _device->CreateDescriptorHeap(&dsvHeapDesc, IID_PPV_ARGS(&m_dsvHeap))))
            {
                return hr;
            }
        }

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
        if (FAILED(hr = _device->CreateCommittedResource(
            &depthHeapProperties,
            D3D12_HEAP_FLAG_NONE,
            &depthResourceDesc,
            D3D12_RESOURCE_STATE_DEPTH_WRITE,
            &depthClearValue,
            IID_PPV_ARGS(&m_depthStencil))))
        {
            return hr;
        }
        _device->CreateDepthStencilView(
            m_depthStencil.Get(),
            nullptr,
            m_dsvHeap->GetCPUDescriptorHandleForHeapStart());
        return S_OK;
    }

    HRESULT Dx12Core::InitScene()
    {
        HRESULT hr;
        m_scene = CreateDefaultScene();
        std::vector<PointLight> pointLights;
        m_scene.CollectPointLights(pointLights, 0.0f);
        if (pointLights.size() > 3)
        {
            return E_INVALIDARG;
        }

        D3D12_HEAP_PROPERTIES lightHeapProperties = CD3DX12_HEAP_PROPERTIES(D3D12_HEAP_TYPE_UPLOAD);
        D3D12_RESOURCE_DESC lightBufferDesc = CD3DX12_RESOURCE_DESC::Buffer(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
        if (FAILED(hr = _device->CreateCommittedResource(
            &lightHeapProperties,
            D3D12_HEAP_FLAG_NONE,
            &lightBufferDesc,
            D3D12_RESOURCE_STATE_GENERIC_READ,
            nullptr,
            IID_PPV_ARGS(&m_lightConstantsBuffer))))
        {
            return hr;
        }
        D3D12_RANGE noReadRange = {};
        if (FAILED(hr = m_lightConstantsBuffer->Map(
            0,
            &noReadRange,
            reinterpret_cast<void**>(&m_mappedLightConstants))))
        {
            return hr;
        }
        *m_mappedLightConstants = {};
        m_mappedLightConstants->keyLightDirectionIntensity = m_scene.keyLightDirectionIntensity;
        m_mappedLightConstants->keyLightColor = m_scene.keyLightColor;
        m_mappedLightConstants->fillLightDirectionIntensity = m_scene.fillLightDirectionIntensity;
        m_mappedLightConstants->fillLightColor = m_scene.fillLightColor;
        for (size_t i = 0; i < pointLights.size(); ++i)
        {
            const PointLight& light = pointLights[i];
            m_mappedLightConstants->pointLightPositionIntensity[i] =
                XMFLOAT4(light.position.x, light.position.y, light.position.z, light.intensity);
            m_mappedLightConstants->pointLightColorRadius[i] =
                XMFLOAT4(light.color.x, light.color.y, light.color.z, light.radius);
        }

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
        if (FAILED(hr = D3D12SerializeRootSignature(
            &rootSignatureDesc,
            D3D_ROOT_SIGNATURE_VERSION_1,
            &signature,
            nullptr)))
        {
            return hr;
        }
        if (FAILED(hr = _device->CreateRootSignature(
            0,
            signature->GetBufferPointer(),
            signature->GetBufferSize(),
            IID_PPV_ARGS(&m_sceneRootSignature))))
        {
            return hr;
        }

        std::vector<char> vertexShader;
        std::vector<char> pixelShader;
        if (FAILED(hr = ReadShaderFile(L"Assets\\Cso\\scene_vs.cso", vertexShader)))
        {
            return hr;
        }
        if (FAILED(hr = ReadShaderFile(L"Assets\\Cso\\scene_ps.cso", pixelShader)))
        {
            return hr;
        }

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
        if (FAILED(hr = _device->CreateGraphicsPipelineState(&pipelineDesc, IID_PPV_ARGS(&m_pipelineState))))
        {
            return hr;
        }

        if (FAILED(hr = CreateDepthStencilResources(_width, _height)))
        {
            return hr;
        }

        m_models.resize(static_cast<size_t>(ModelId::Count));
        if (FAILED(hr = LoadObjModel(L"cube.obj", { 1.0f, 1.0f, 1.0f, 1.0f }, m_models[static_cast<size_t>(ModelId::Cube)])) ||
            FAILED(hr = CreateSphereModel(m_models[static_cast<size_t>(ModelId::Sphere)])) ||
            FAILED(hr = CreateCylinderModel(m_models[static_cast<size_t>(ModelId::Cylinder)])) ||
            FAILED(hr = CreateTorusModel(m_models[static_cast<size_t>(ModelId::Torus)])))
        {
            return hr;
        }

        const float floorHeight = -1.15f;
        const XMFLOAT4 floorColor = { 0.035f, 0.055f, 0.085f, 1.0f };
        const XMFLOAT3 floorNormal = { 0.0f, 1.0f, 0.0f };
        const SceneVertex floorVertices[] =
        {
            { { -18.0f, floorHeight, -18.0f }, floorColor, floorNormal },
            { {  18.0f, floorHeight, -18.0f }, floorColor, floorNormal },
            { {  18.0f, floorHeight,  18.0f }, floorColor, floorNormal },
            { { -18.0f, floorHeight, -18.0f }, floorColor, floorNormal },
            { {  18.0f, floorHeight,  18.0f }, floorColor, floorNormal },
            { { -18.0f, floorHeight,  18.0f }, floorColor, floorNormal }
        };
        Model& floor = m_models[static_cast<size_t>(ModelId::Floor)];
        floor.vertexCount = _countof(floorVertices);
        const UINT floorBufferSize = sizeof(floorVertices);
        if (FAILED(hr = CreateUploadBuffer(floorVertices, floorBufferSize, floor.vertexBuffer)))
        {
            return hr;
        }
        floor.vertexBufferView.BufferLocation = floor.vertexBuffer->GetGPUVirtualAddress();
        floor.vertexBufferView.StrideInBytes = sizeof(SceneVertex);
        floor.vertexBufferView.SizeInBytes = floorBufferSize;

        m_viewport = CD3DX12_VIEWPORT(0.0f, 0.0f, static_cast<float>(_width), static_cast<float>(_height));
        m_scissorRect = CD3DX12_RECT(0, 0, static_cast<LONG>(_width), static_cast<LONG>(_height));
        return S_OK;
    }

    HRESULT Dx12Core::ResizeSwapChain(UINT width, UINT height)
    {
        if (width == 0 || height == 0 || (width == _width && height == _height))
        {
            return S_OK;
        }

        HRESULT hr;
        const UINT64 fenceValue = ++m_fenceValue;
        if (FAILED(hr = _commandQueue->Signal(m_fence.Get(), fenceValue)))
        {
            return hr;
        }
        if (m_fence->GetCompletedValue() < fenceValue)
        {
            if (FAILED(hr = m_fence->SetEventOnCompletion(fenceValue, m_fenceEvent)))
            {
                return hr;
            }
            if (WaitForSingleObject(m_fenceEvent, INFINITE) != WAIT_OBJECT_0)
            {
                return HRESULT_FROM_WIN32(GetLastError());
            }
        }

        for (UINT i = 0; i < FrameCount; ++i)
        {
            _renderTargets[i].Reset();
            m_frameFenceValues[i] = 0;
        }
        m_depthStencil.Reset();

        if (FAILED(hr = _swapChain->ResizeBuffers(FrameCount, width, height, DXGI_FORMAT_R8G8B8A8_UNORM, 0)))
        {
            return hr;
        }

        _width = width;
        _height = height;
        _aspectRatio = static_cast<float>(width) / static_cast<float>(height);
        _frameIndex = _swapChain->GetCurrentBackBufferIndex();
        CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(_rtvHeap->GetCPUDescriptorHandleForHeapStart());
        for (UINT i = 0; i < FrameCount; ++i)
        {
            if (FAILED(hr = _swapChain->GetBuffer(i, IID_PPV_ARGS(&_renderTargets[i]))))
            {
                return hr;
            }
            _device->CreateRenderTargetView(_renderTargets[i].Get(), nullptr, rtvHandle);
            rtvHandle.Offset(1, _rtvDescriptorSize);
        }
        if (FAILED(hr = CreateDepthStencilResources(width, height)))
        {
            return hr;
        }

        m_viewport = CD3DX12_VIEWPORT(0.0f, 0.0f, static_cast<float>(width), static_cast<float>(height));
        m_scissorRect = CD3DX12_RECT(0, 0, static_cast<LONG>(width), static_cast<LONG>(height));
        return S_OK;
    }

    void Dx12Core::UpdateCamera(float deltaSeconds)
    {
        const bool captureMouse = ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureMouse;
        const bool captureKeyboard = ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().WantCaptureKeyboard;

        if (!captureMouse && GetForegroundWindow() == _hWnd && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0)
        {
            POINT mousePosition;
            if (GetCursorPos(&mousePosition) && ScreenToClient(_hWnd, &mousePosition))
            {
                if (m_hasMousePosition)
                {
                    m_cameraYaw += static_cast<float>(mousePosition.x - m_previousMousePosition.x) * 0.005f;
                    m_cameraPitch -= static_cast<float>(mousePosition.y - m_previousMousePosition.y) * 0.005f;
                    m_cameraPitch = (std::max)(-XM_PIDIV2 + 0.01f, (std::min)(XM_PIDIV2 - 0.01f, m_cameraPitch));
                }
                m_previousMousePosition = mousePosition;
                m_hasMousePosition = true;
            }
        }
        else
        {
            m_hasMousePosition = false;
        }

        const bool isFocused = !captureKeyboard && GetForegroundWindow() == _hWnd;
        const float forwardInput = isFocused
            ? ((GetAsyncKeyState('W') & 0x8000) != 0 ? 1.0f : 0.0f) -
              ((GetAsyncKeyState('S') & 0x8000) != 0 ? 1.0f : 0.0f)
            : 0.0f;
        const float rightInput = isFocused
            ? ((GetAsyncKeyState('D') & 0x8000) != 0 ? 1.0f : 0.0f) -
              ((GetAsyncKeyState('A') & 0x8000) != 0 ? 1.0f : 0.0f)
            : 0.0f;
        const float upInput = isFocused
            ? ((GetAsyncKeyState('E') & 0x8000) != 0 ? 1.0f : 0.0f) -
              ((GetAsyncKeyState('Q') & 0x8000) != 0 ? 1.0f : 0.0f)
            : 0.0f;

        XMVECTOR movement = XMVectorSet(
            sinf(m_cameraYaw) * forwardInput + cosf(m_cameraYaw) * rightInput,
            upInput,
            cosf(m_cameraYaw) * forwardInput - sinf(m_cameraYaw) * rightInput,
            0.0f);
        if (XMVectorGetX(XMVector3LengthSq(movement)) > 0.0f)
        {
            movement = XMVector3Normalize(movement);
            XMVECTOR position = XMLoadFloat3(&m_cameraPosition);
            position = XMVectorAdd(position, XMVectorScale(movement, 5.0f * deltaSeconds));
            XMStoreFloat3(&m_cameraPosition, position);
        }
    }

    HRESULT Dx12Core::InitImGui()
    {
        D3D12_DESCRIPTOR_HEAP_DESC srvHeapDesc = {};
        srvHeapDesc.NumDescriptors = 64;
        srvHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        srvHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        ThrowIfFailed(_device->CreateDescriptorHeap(&srvHeapDesc, IID_PPV_ARGS(&m_srvHeap)));
        m_srvDescriptorSize = _device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        m_nextSrvIndex = 0;
        m_freeSrvIndices.clear();

        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
        ImGui::StyleColorsDark();

        if (!ImGui_ImplWin32_Init(_hWnd))
        {
            return E_FAIL;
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
            auto* core = static_cast<Dx12Core*>(info->UserData);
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
            auto* core = static_cast<Dx12Core*>(info->UserData);
            const SIZE_T startPtr = core->m_srvHeap->GetCPUDescriptorHandleForHeapStart().ptr;
            if (cpuDescHandle.ptr >= startPtr && core->m_srvDescriptorSize > 0)
            {
                const UINT index = static_cast<UINT>((cpuDescHandle.ptr - startPtr) / core->m_srvDescriptorSize);
                core->m_freeSrvIndices.push_back(index);
            }
        };

        if (!ImGui_ImplDX12_Init(&initInfo))
        {
            ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext();
            return E_FAIL;
        }

        m_imguiInitialized = true;
        return S_OK;
    }

    HRESULT Dx12Core::OnInit()
    {
        HRESULT hr = InitDevice();
        if (FAILED(hr))
        {
            return hr;
        }
        return InitImGui();
    }

    HRESULT Dx12Core::OnResize(UINT width, UINT height)
    {
        if (!_swapChain || !m_fence || !m_fenceEvent)
        {
            return S_OK;
        }
        return ResizeSwapChain(width, height);
    }

    HRESULT Dx12Core::OnRender()
    {
        RECT clientRect;
        if (!GetClientRect(_hWnd, &clientRect))
        {
            return HRESULT_FROM_WIN32(GetLastError());
        }
        const UINT clientWidth = static_cast<UINT>(clientRect.right - clientRect.left);
        const UINT clientHeight = static_cast<UINT>(clientRect.bottom - clientRect.top);
        if (clientWidth == 0 || clientHeight == 0)
        {
            return S_OK;
        }

        HRESULT hr;
        if (FAILED(hr = ResizeSwapChain(clientWidth, clientHeight)))
        {
            return hr;
        }

        const ULONGLONG currentTime = GetTickCount64();
        const float deltaSeconds = m_previousFrameTime == 0
            ? 0.0f
            : (std::min)(static_cast<float>(currentTime - m_previousFrameTime) / 1000.0f, 0.1f);
        m_previousFrameTime = currentTime;
        UpdateCamera(deltaSeconds);

        if (m_imguiInitialized)
        {
            ImGui_ImplDX12_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();
            ImGui::DockSpaceOverViewport(0, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

            ImGui::Begin("FcEngine Status");
            ImGui::Text("Milestone 1: ImGui Docking + DXC Ready");
            ImGui::Text("Resolution: %ux%u", _width, _height);
            ImGui::Text("FPS: %.1f (%.2f ms)", ImGui::GetIO().Framerate, 1000.0f / (std::max)(ImGui::GetIO().Framerate, 1.0f));
            ImGui::End();

            ImGui::Render();
        }

        if (m_fence->GetCompletedValue() < m_frameFenceValues[_frameIndex])
        {
            if (FAILED(hr = m_fence->SetEventOnCompletion(m_frameFenceValues[_frameIndex], m_fenceEvent)))
            {
                return hr;
            }
            WaitForSingleObject(m_fenceEvent, INFINITE);
        }
        if (FAILED(hr = _commandAllocators[_frameIndex]->Reset()))
        {
            return hr;
        }
        if (FAILED(hr = m_commandList->Reset(_commandAllocators[_frameIndex].Get(), nullptr)))
        {
            return hr;
        }

        CD3DX12_RESOURCE_BARRIER barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            _renderTargets[_frameIndex].Get(),
            D3D12_RESOURCE_STATE_PRESENT,
            D3D12_RESOURCE_STATE_RENDER_TARGET);
        m_commandList->ResourceBarrier(1, &barrier);

        CD3DX12_CPU_DESCRIPTOR_HANDLE rtvHandle(
            _rtvHeap->GetCPUDescriptorHandleForHeapStart(),
            _frameIndex,
            _rtvDescriptorSize);
        const float clearColor[] = { 0.08f, 0.10f, 0.14f, 1.0f };
        m_commandList->ClearRenderTargetView(rtvHandle, clearColor, 0, nullptr);
        m_commandList->ClearDepthStencilView(
            m_dsvHeap->GetCPUDescriptorHandleForHeapStart(),
            D3D12_CLEAR_FLAG_DEPTH,
            1.0f,
            0,
            0,
            nullptr);

        m_commandList->SetGraphicsRootSignature(m_sceneRootSignature.Get());
        m_commandList->SetGraphicsRootConstantBufferView(1, m_lightConstantsBuffer->GetGPUVirtualAddress());
        m_commandList->SetPipelineState(m_pipelineState.Get());
        m_commandList->RSSetViewports(1, &m_viewport);
        m_commandList->RSSetScissorRects(1, &m_scissorRect);
        m_commandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = m_dsvHeap->GetCPUDescriptorHandleForHeapStart();
        m_commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, &dsvHandle);

        const XMVECTOR cameraPosition = XMLoadFloat3(&m_cameraPosition);
        const XMVECTOR cameraForward = XMVectorSet(
            sinf(m_cameraYaw) * cosf(m_cameraPitch),
            sinf(m_cameraPitch),
            cosf(m_cameraYaw) * cosf(m_cameraPitch),
            0.0f);
        XMMATRIX view = XMMatrixLookToLH(
            cameraPosition,
            cameraForward,
            XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f));
        XMMATRIX projection = XMMatrixPerspectiveFovLH(
            XM_PIDIV4,
            static_cast<float>(_width) / static_cast<float>(_height),
            0.1f,
            100.0f);

        static const ULONGLONG startTime = GetTickCount64();
        const float elapsedSeconds = static_cast<float>(GetTickCount64() - startTime) / 1000.0f;

        RenderQueue renderQueue;
        m_scene.Render(renderQueue, elapsedSeconds);
        renderQueue.SortForBatching();

        UINT previousModelIndex = static_cast<UINT>(ModelId::Count);
        for (const RenderItem& item : renderQueue.items)
        {
            const UINT modelIndex = static_cast<UINT>(item.model);
            Model& model = m_models[modelIndex];
            if (modelIndex != previousModelIndex)
            {
                m_commandList->IASetVertexBuffers(0, 1, &model.vertexBufferView);
                previousModelIndex = modelIndex;
            }

            const XMMATRIX world = XMLoadFloat4x4(&item.world);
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
                XMFLOAT4(m_cameraPosition.x, m_cameraPosition.y, m_cameraPosition.z, 1.0f),
                item.tint,
                item.material
            };
            m_commandList->SetGraphicsRoot32BitConstants(0, 60, &constants, 0);
            m_commandList->DrawInstanced(model.vertexCount, 1, 0, 0);
        }

        if (m_imguiInitialized)
        {
            ID3D12DescriptorHeap* descriptorHeaps[] = { m_srvHeap.Get() };
            m_commandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);
            ImGui_ImplDX12_RenderDrawData(ImGui::GetDrawData(), m_commandList.Get());
        }

        barrier = CD3DX12_RESOURCE_BARRIER::Transition(
            _renderTargets[_frameIndex].Get(),
            D3D12_RESOURCE_STATE_RENDER_TARGET,
            D3D12_RESOURCE_STATE_PRESENT);
        m_commandList->ResourceBarrier(1, &barrier);
        if (FAILED(hr = m_commandList->Close()))
        {
            return hr;
        }

        ID3D12CommandList* commandLists[] = { m_commandList.Get() };
        _commandQueue->ExecuteCommandLists(_countof(commandLists), commandLists);
        const UINT64 fenceValue = ++m_fenceValue;
        if (FAILED(hr = _commandQueue->Signal(m_fence.Get(), fenceValue)))
        {
            return hr;
        }
        m_frameFenceValues[_frameIndex] = fenceValue;
        if (FAILED(hr = _swapChain->Present(1, 0)))
        {
            return hr;
        }
        _frameIndex = _swapChain->GetCurrentBackBufferIndex();
        return S_OK;
    }

    void Dx12Core::OnDestroy()
    {
        if (_commandQueue && m_fence)
        {
            const UINT64 fenceValue = ++m_fenceValue;
            if (SUCCEEDED(_commandQueue->Signal(m_fence.Get(), fenceValue)))
            {
                if (m_fence->GetCompletedValue() < fenceValue)
                {
                    if (SUCCEEDED(m_fence->SetEventOnCompletion(fenceValue, m_fenceEvent)))
                    {
                        WaitForSingleObject(m_fenceEvent, INFINITE);
                    }
                }
            }
        }
        if (m_mappedLightConstants != nullptr && m_lightConstantsBuffer)
        {
            m_lightConstantsBuffer->Unmap(0, nullptr);
            m_mappedLightConstants = nullptr;
        }
        if (m_imguiInitialized)
        {
            ImGui_ImplDX12_Shutdown();
            ImGui_ImplWin32_Shutdown();
            ImGui::DestroyContext();
            m_imguiInitialized = false;
        }
        if (m_fenceEvent)
        {
            CloseHandle(m_fenceEvent);
            m_fenceEvent = nullptr;
        }
    }

    _Use_decl_annotations_
    void Dx12Core::GetHardwareAdapter(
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
