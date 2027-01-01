#pragma once

#include <DirectXMath.h>
#include <cstdint>
#include <string>
#include <vector>

namespace FDX
{
	struct SceneVertex
	{
		DirectX::XMFLOAT3 position;
		DirectX::XMFLOAT4 color;
		DirectX::XMFLOAT3 normal;
	};

	struct MeshData
	{
		std::vector<SceneVertex> vertices;
		std::vector<uint32_t> indices;
	};

	bool LoadObjMesh(const std::wstring& filePath, const DirectX::XMFLOAT4& color, MeshData& outMesh);
	MeshData CreateSphereMesh(uint32_t stacks = 24, uint32_t slices = 48);
	MeshData CreateCylinderMesh(uint32_t slices = 48);
	MeshData CreateTorusMesh(uint32_t majorSegments = 48, uint32_t minorSegments = 16);
	MeshData CreateFloorMesh(float halfExtent = 18.0f, float floorHeight = -1.15f);
}
