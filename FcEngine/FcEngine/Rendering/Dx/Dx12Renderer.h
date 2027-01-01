#pragma once

#include "DxCoreBase.h"
#include "../IRenderer.h"
#include "../../Core/Model.h"

#include <wrl.h>
using Microsoft::WRL::ComPtr;

#include <directx/d3d12.h>
#include <directx/d3dx12.h>
#include <dxgi1_6.h>
#include <DirectXMath.h>
#include <stdexcept>
#include <string>
#include <vector>

#ifndef ThrowIfFailed
#define ThrowIfFailed(hr)                                                      \
    do                                                                         \
    {                                                                          \
        HRESULT _hr = (hr);                                                    \
        if (FAILED(_hr))                                                       \
        {                                                                      \
            throw std::runtime_error("DirectX call failed");                   \
        }                                                                      \
    } while (false)
#endif

#pragma comment (lib, "DXGI.lib")
#pragma comment (lib, "D3D12.lib")

namespace FcEngine::Rendering::Dx12
{
	struct Dx12Model
	{
		ComPtr<ID3D12Resource> vertexBuffer;
		D3D12_VERTEX_BUFFER_VIEW vertexBufferView = {};
		UINT vertexCount = 0;
		UINT rayVertexOffset = 0;
		std::vector<Core::SceneVertex> cpuVertices;
		ComPtr<ID3D12Resource> bottomLevelAS;
	};

	/// <summary>
	/// DirectX 12 renderer implementing IRenderer with offscreen viewport support.
	/// </summary>
	class Dx12Renderer : public DxCoreBase, public FcEngine::Rendering::IRenderer
	{
	public:
		Dx12Renderer();
		~Dx12Renderer() override;

		// IRenderer
		bool Initialize(void* nativeWindowHandle, uint32_t width, uint32_t height) override;
		void Shutdown() override;
		void Resize(uint32_t width, uint32_t height) override;
		void ResizeViewport(uint32_t width, uint32_t height) override;

		void BeginFrame() override;
		void RenderScene(
			const Core::Scene& scene,
			const Core::Camera& camera,
			const RenderSettings& settings,
			float elapsedSeconds) override;
		void RenderUI(ImDrawData* drawData) override;
		void EndFrame() override;

		ViewportImageHandle GetViewportTextureHandle() const override;
		uint32_t GetViewportWidth() const override { return m_viewportWidth; }
		uint32_t GetViewportHeight() const override { return m_viewportHeight; }
		BackendCapabilities GetCapabilities() const override { return m_capabilities; }

		bool InitImGuiBackend() override;
		void ShutdownImGuiBackend() override;
		void NewFrameImGuiBackend() override;

		HRESULT OnInit() override { return S_OK; }

	private:
		static constexpr UINT FrameCount = 2;
		static constexpr UINT kViewportSrvIndex = 0;
		static constexpr UINT kViewportUavIndex = 1;
		static constexpr UINT kImGuiSrvStartIndex = 16;
		static constexpr UINT kTotalSrvDescriptors = 64;

		void InitDevice();
		void InitPipelineAndModels();
		void CreateDescriptorHeaps();
		void CreateSwapChainRenderTargetViews();
		void CreateViewportResources(uint32_t width, uint32_t height);
		void CreateDepthStencilResources(uint32_t width, uint32_t height);
		void ResizeSwapChain(uint32_t width, uint32_t height);
		void WaitForGpu();
		void UploadMesh(const Core::MeshData& mesh, Dx12Model& outModel);
		void CreateUploadBuffer(const void* data, UINT size, ComPtr<ID3D12Resource>& buffer);
		void TransitionViewportResource(D3D12_RESOURCE_STATES targetState);
		bool InitializeRayTracing();
		void BuildRayTracingScene(const Core::RenderQueue& renderQueue, const Core::Camera& camera);
		void DispatchRayTracing();
		void ReleaseRayTracing();

		void GetHardwareAdapter(
			_In_ IDXGIFactory1* pFactory,
			_Outptr_result_maybenull_ IDXGIAdapter1** ppAdapter,
			bool requestHighPerformanceAdapter = false);

		ComPtr<IDXGISwapChain3> _swapChain;
		ComPtr<ID3D12Device> _device;
		ComPtr<ID3D12Resource> _renderTargets[FrameCount];
		ComPtr<ID3D12CommandAllocator> _commandAllocators[FrameCount];
		ComPtr<ID3D12CommandQueue> _commandQueue;
		ComPtr<ID3D12DescriptorHeap> _rtvHeap;
		ComPtr<ID3D12PipelineState> m_pipelineState;
		ComPtr<ID3D12GraphicsCommandList> m_commandList;
		ComPtr<ID3D12Fence> m_fence;
		ComPtr<ID3D12RootSignature> m_sceneRootSignature;
		ComPtr<ID3D12DescriptorHeap> m_dsvHeap;
		ComPtr<ID3D12DescriptorHeap> m_srvHeap;
		ComPtr<ID3D12Device5> m_dxrDevice;
		ComPtr<ID3D12GraphicsCommandList4> m_dxrCommandList;
		ComPtr<ID3D12RootSignature> m_dxrGlobalRootSignature;
		ComPtr<ID3D12RootSignature> m_dxrLocalRootSignature;
		ComPtr<ID3D12StateObject> m_dxrStateObject;
		ComPtr<ID3D12StateObjectProperties> m_dxrStateProperties;
		ComPtr<ID3D12Resource> m_raytracingVertexBuffer;
		ComPtr<ID3D12Resource> m_raytracingItemBuffer;
		ComPtr<ID3D12Resource> m_raytracingFrameBuffer;
		ComPtr<ID3D12Resource> m_tlas;
		ComPtr<ID3D12Resource> m_tlasScratch;
		ComPtr<ID3D12Resource> m_instanceDescs;
		ComPtr<ID3D12Resource> m_shaderBindingTable;
		UINT64 m_sbtRayGenSize = 0;
		UINT64 m_sbtMissSize = 0;
		UINT64 m_sbtHitSize = 0;
		UINT m_maxRayInstances = 0;

		// Offscreen viewport render target (shared for Rasterization RTV & DXR UAV)
		ComPtr<ID3D12Resource> m_viewportColorTexture;
		ComPtr<ID3D12Resource> m_depthStencil;
		D3D12_RESOURCE_STATES m_viewportResourceState = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
		uint32_t m_viewportWidth = 0;
		uint32_t m_viewportHeight = 0;
		uint64_t m_viewportGeneration = 0;

		ComPtr<ID3D12Resource> m_lightConstantsBuffer;
		Core::SceneLightConstants* m_mappedLightConstants = nullptr;

		UINT _rtvDescriptorSize = 0;
		UINT m_srvDescriptorSize = 0;
		UINT m_nextSrvIndex = kImGuiSrvStartIndex;
		std::vector<UINT> m_freeSrvIndices;

		bool m_imguiBackendInitialized = false;
		bool m_frameOpen = false;
		UINT64 m_fenceValue = 0;
		UINT64 m_frameFenceValues[FrameCount] = {};
		HANDLE m_fenceEvent = nullptr;
		UINT _frameIndex = 0;

		std::vector<Dx12Model> m_models;
		BackendCapabilities m_capabilities;
	};
}
