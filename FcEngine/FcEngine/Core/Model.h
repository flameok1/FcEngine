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
	using BuiltinMeshArray = std::array<MeshData, static_cast<size_t>(ModelId::Count)>;
	BuiltinMeshArray CreateBuiltinMeshes();
}
