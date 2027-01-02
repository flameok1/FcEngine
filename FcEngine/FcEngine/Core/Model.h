#pragma once

#include "Math.h"
#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace FcEngine::Core
{
	enum class ModelId : unsigned int
	{
		Cube,
		Sphere,
		Cylinder,
		Plane,
		Torus,
		Count
	};

	struct SceneVertex
	{
		FMath::Vector3 position;
		FMath::Vector4 color;
		FMath::Vector3 normal;
	};

	struct MeshData
	{
		std::vector<SceneVertex> vertices;
		std::vector<uint32_t> indices;
	};

	bool LoadObjMesh(const std::string& filePath, const FMath::Vector4& color, MeshData& outMesh);
	MeshData CreateCubeMesh();
	MeshData CreateSphereMesh(uint32_t stacks = 32, uint32_t slices = 64);
	MeshData CreateCylinderMesh(uint32_t slices = 64);
	MeshData CreatePlaneMesh();
	MeshData CreateTorusMesh(uint32_t majorSegments = 48, uint32_t minorSegments = 24);
	using BuiltinMeshArray = std::array<MeshData, static_cast<size_t>(ModelId::Count)>;
	BuiltinMeshArray CreateBuiltinMeshes();
}
