#include "Model.h"

#include <cmath>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifndef FCENGINE_ASSET_DIR
#define FCENGINE_ASSET_DIR "Assets/Models"
#endif

namespace FcEngine::Core
{
	bool LoadObjMesh(const std::string& filePath, const FMath::Vector4& color, MeshData& outMesh)
	{
		std::ifstream file(filePath);
		if (!file)
			return false;

		std::vector<FMath::Vector3> positions;
		std::vector<std::array<uint32_t, 3>> triangles;
		std::string line;
		while (std::getline(file, line))
		{
			std::istringstream stream(line);
			std::string prefix;
			stream >> prefix;
			if (prefix == "v")
			{
				FMath::Vector3 position{};
				if (!(stream >> position.x >> position.y >> position.z))
					return false;
				positions.push_back(position);
			}
			else if (prefix == "f")
			{
				std::vector<uint32_t> face;
				std::string token;
				while (stream >> token)
				{
					const size_t slash = token.find('/');
					const std::string positionIndex = token.substr(0, slash);
					if (positionIndex.empty())
						return false;
					int index = 0;
					try { index = std::stoi(positionIndex); }
					catch (...) { return false; }
					const int resolved = index > 0
						? index - 1
						: static_cast<int>(positions.size()) + index;
					if (resolved < 0 || static_cast<size_t>(resolved) >= positions.size())
						return false;
					face.push_back(static_cast<uint32_t>(resolved));
				}
				if (face.size() < 3)
					return false;
				for (size_t i = 1; i + 1 < face.size(); ++i)
					triangles.push_back({ face[0], face[i], face[i + 1] });
			}
		}

		MeshData loaded;
		loaded.vertices.reserve(triangles.size() * 3);
		for (const auto& triangle : triangles)
		{
			const auto& a = positions[triangle[0]];
			const auto& b = positions[triangle[1]];
			const auto& c = positions[triangle[2]];
			const float ux = b.x - a.x, uy = b.y - a.y, uz = b.z - a.z;
			const float vx = c.x - a.x, vy = c.y - a.y, vz = c.z - a.z;
			const float nx = uz * vy - uy * vz;
			const float ny = ux * vz - uz * vx;
			const float nz = uy * vx - ux * vy;
			const float length = std::sqrt(nx * nx + ny * ny + nz * nz);
			if (length <= 1e-8f)
				return false;
			const FMath::Vector3 normal{ nx / length, ny / length, nz / length };
			loaded.vertices.push_back({ a, color, normal });
			loaded.vertices.push_back({ b, color, normal });
			loaded.vertices.push_back({ c, color, normal });
		}
		if (loaded.vertices.empty())
			return false;
		outMesh = std::move(loaded);
		return true;
	}

	BuiltinMeshArray CreateBuiltinMeshes()
	{
		BuiltinMeshArray meshes;
		const FMath::Vector4 white{ 1.0f, 1.0f, 1.0f, 1.0f };
		const char* const files[] = { "cube.obj", "sphere.obj", "cylinder.obj" };
		for (size_t i = 0; i < meshes.size(); ++i)
		{
			const std::string path = std::string(FCENGINE_ASSET_DIR) + "/" + files[i];
			if (!LoadObjMesh(path, white, meshes[i]))
				throw std::runtime_error("Failed to load shared model asset: " + path);
		}
		return meshes;
	}
}
