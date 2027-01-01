#pragma once

#include "DxCoreBase.h"
//使用ComPtr必備
#include <wrl.h>
using Microsoft::WRL::ComPtr;

#include <directx/d3d12.h>
#include <directx/d3dx12.h>
#include <dxgi1_6.h>
#include <d3dcompiler.h>
#include <DirectXMath.h>
#include <vector>
#include "Model.h"
#include "Scene.h"
#include <stdexcept>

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



namespace FDX
{
	class DxCoreBase;

	/// <summary>
	/// use DirectX 12
	/// </summary>
	class Dx12Core : DxCoreBase
	{
	public:
		Dx12Core(UINT width, UINT height, std::wstring name, HWND wnd);
	private:
		//ComPtr vs shared_ptr ...主要是ComPtr會呼叫release()...

		static const UINT FrameCount = 2;

		CD3DX12_VIEWPORT m_viewport;
		CD3DX12_RECT m_scissorRect;
		ComPtr<IDXGISwapChain3> _swapChain;
		ComPtr<ID3D12Device> _device;
		ComPtr<ID3D12Resource> _renderTargets[FrameCount];
		ComPtr<ID3D12CommandAllocator> _commandAllocators[FrameCount];
		ComPtr<ID3D12CommandQueue> _commandQueue;
		ComPtr<ID3D12RootSignature> m_rootSignature;
		ComPtr<ID3D12DescriptorHeap> _rtvHeap;
		ComPtr<ID3D12PipelineState> m_pipelineState;
		ComPtr<ID3D12GraphicsCommandList> m_commandList;
		ComPtr<ID3D12Fence> m_fence;
		ComPtr<ID3D12RootSignature> m_sceneRootSignature;
		ComPtr<ID3D12DescriptorHeap> m_dsvHeap;
		ComPtr<ID3D12DescriptorHeap> m_srvHeap;
		ComPtr<ID3D12Resource> m_depthStencil;
		ComPtr<ID3D12Resource> m_lightConstantsBuffer;
		SceneLightConstants* m_mappedLightConstants = nullptr;
		Scene m_scene;
		DirectX::XMFLOAT3 m_cameraPosition = { 6.5f, 5.2f, -8.5f };
		float m_cameraYaw = -0.652f;
		float m_cameraPitch = -0.470f;
		POINT m_previousMousePosition = {};
		bool m_hasMousePosition = false;
		ULONGLONG m_previousFrameTime = 0;
		UINT _rtvDescriptorSize;
		UINT m_srvDescriptorSize = 0;
		UINT m_nextSrvIndex = 0;
		std::vector<UINT> m_freeSrvIndices;
		bool m_imguiInitialized = false;
		UINT64 m_fenceValue;
		UINT64 m_frameFenceValues[FrameCount] = {};
		HANDLE m_fenceEvent;

		std::vector<Model> m_models;

		

		/// <summary>
		/// 目前swapchain的index
		/// </summary>
		UINT _frameIndex;
	protected:
	public:
		virtual HRESULT OnInit();
		HRESULT OnRender();
		HRESULT OnResize(UINT width, UINT height);
		void OnDestroy();
	private:
		/// <summary>
		/// 初始化device，Dx9只有Device，Dx11和Dx12多少有改變如SwapChain等，統一叫Device
		/// </summary>
		HRESULT InitDevice();
		HRESULT InitImGui();
		HRESULT InitScene();
		HRESULT ResizeSwapChain(UINT width, UINT height);
		HRESULT CreateDepthStencilResources(UINT width, UINT height);
		void UpdateCamera(float deltaSeconds);
		HRESULT CreateUploadBuffer(const void* data, UINT size, ComPtr<ID3D12Resource>& buffer);
		HRESULT LoadObjModel(const wchar_t* fileName, const DirectX::XMFLOAT4& color, Model& model);
		HRESULT CreateSphereModel(Model& model);
		HRESULT CreateCylinderModel(Model& model);
		HRESULT CreateTorusModel(Model& model);

		void GetHardwareAdapter(
			_In_ IDXGIFactory1* pFactory,
			_Outptr_result_maybenull_ IDXGIAdapter1** ppAdapter,
			bool requestHighPerformanceAdapter = false);
	};
}