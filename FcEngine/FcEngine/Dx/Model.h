#pragma once

#include <d3d12.h>
#include <wrl.h>

namespace FDX
{
	struct Model
	{
		Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer;
		D3D12_VERTEX_BUFFER_VIEW vertexBufferView = {};
		UINT vertexCount = 0;
	};
}
