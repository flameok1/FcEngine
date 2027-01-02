#include "Model.h"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>
#include <sstream>
#include <utility>

namespace FcEngine::Core
{
	namespace
	{
		constexpr FMath::Vector4 kDefaultColor{ 1.0f, 1.0f, 1.0f, 1.0f };
		constexpr float kPi = std::numbers::pi_v<float>;
		constexpr float kTwoPi = 2.0f * kPi;
	}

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

	MeshData CreateCubeMesh()
	{
		MeshData mesh;
		mesh.vertices.reserve(36);

		auto AddFace = [&](
			const FMath::Vector3& p0,
			const FMath::Vector3& p1,
			const FMath::Vector3& p2,
			const FMath::Vector3& p3,
			const FMath::Vector3& normal)
		{
			const SceneVertex v0{ p0, kDefaultColor, normal };
			const SceneVertex v1{ p1, kDefaultColor, normal };
			const SceneVertex v2{ p2, kDefaultColor, normal };
			const SceneVertex v3{ p3, kDefaultColor, normal };
			mesh.vertices.insert(mesh.vertices.end(), { v0, v1, v2, v0, v2, v3 });
		};

		// 1x1x1 unit cube centered at origin ([-0.5, 0.5] per axis)
		AddFace({ -0.5f, -0.5f, -0.5f }, {  0.5f, -0.5f, -0.5f }, {  0.5f,  0.5f, -0.5f }, { -0.5f,  0.5f, -0.5f }, {  0.0f,  0.0f, -1.0f });
		AddFace({  0.5f, -0.5f,  0.5f }, { -0.5f, -0.5f,  0.5f }, { -0.5f,  0.5f,  0.5f }, {  0.5f,  0.5f,  0.5f }, {  0.0f,  0.0f,  1.0f });
		AddFace({ -0.5f, -0.5f,  0.5f }, { -0.5f, -0.5f, -0.5f }, { -0.5f,  0.5f, -0.5f }, { -0.5f,  0.5f,  0.5f }, { -1.0f,  0.0f,  0.0f });
		AddFace({  0.5f, -0.5f, -0.5f }, {  0.5f, -0.5f,  0.5f }, {  0.5f,  0.5f,  0.5f }, {  0.5f,  0.5f, -0.5f }, {  1.0f,  0.0f,  0.0f });
		AddFace({ -0.5f,  0.5f, -0.5f }, {  0.5f,  0.5f, -0.5f }, {  0.5f,  0.5f,  0.5f }, { -0.5f,  0.5f,  0.5f }, {  0.0f,  1.0f,  0.0f });
		AddFace({ -0.5f, -0.5f,  0.5f }, {  0.5f, -0.5f,  0.5f }, {  0.5f, -0.5f, -0.5f }, { -0.5f, -0.5f, -0.5f }, {  0.0f, -1.0f,  0.0f });

		return mesh;
	}

	MeshData CreateSphereMesh(uint32_t stacks, uint32_t slices)
	{
		stacks = std::max(stacks, 3u);
		slices = std::max(slices, 3u);

		MeshData mesh;
		mesh.vertices.reserve(static_cast<size_t>(stacks) * slices * 6);
		constexpr float radius = 0.5f;

		auto MakeVertex = [&](float theta, float phi)
		{
			const float sinTheta = std::sin(theta);
			const FMath::Vector3 normal{ sinTheta * std::cos(phi), std::cos(theta), sinTheta * std::sin(phi) };
			const FMath::Vector3 position{ radius * normal.x, radius * normal.y, radius * normal.z };
			return SceneVertex{ position, kDefaultColor, normal };
		};

		for (uint32_t stack = 0; stack < stacks; ++stack)
		{
			const float theta0 = kPi * static_cast<float>(stack) / static_cast<float>(stacks);
			const float theta1 = kPi * static_cast<float>(stack + 1) / static_cast<float>(stacks);
			for (uint32_t slice = 0; slice < slices; ++slice)
			{
				const float phi0 = kTwoPi * static_cast<float>(slice) / static_cast<float>(slices);
				const float phi1 = kTwoPi * static_cast<float>(slice + 1) / static_cast<float>(slices);
				const SceneVertex topLeft = MakeVertex(theta0, phi0);
				const SceneVertex bottomLeft = MakeVertex(theta1, phi0);
				const SceneVertex topRight = MakeVertex(theta0, phi1);
				const SceneVertex bottomRight = MakeVertex(theta1, phi1);
				mesh.vertices.insert(mesh.vertices.end(), { topLeft, bottomLeft, bottomRight, topLeft, bottomRight, topRight });
			}
		}

		return mesh;
	}

	MeshData CreateCylinderMesh(uint32_t slices)
	{
		slices = std::max(slices, 3u);

		MeshData mesh;
		mesh.vertices.reserve(static_cast<size_t>(slices) * 12);

		auto MakeVertex = [&](float angle, float y, const FMath::Vector3& normal)
		{
			const FMath::Vector3 position{ 0.5f * std::cos(angle), y, 0.5f * std::sin(angle) };
			return SceneVertex{ position, kDefaultColor, normal };
		};

		for (uint32_t slice = 0; slice < slices; ++slice)
		{
			const float angle0 = kTwoPi * static_cast<float>(slice) / static_cast<float>(slices);
			const float angle1 = kTwoPi * static_cast<float>(slice + 1) / static_cast<float>(slices);
			const FMath::Vector3 normal0{ std::cos(angle0), 0.0f, std::sin(angle0) };
			const FMath::Vector3 normal1{ std::cos(angle1), 0.0f, std::sin(angle1) };
			const SceneVertex bottom0 = MakeVertex(angle0, -0.5f, normal0);
			const SceneVertex top0 = MakeVertex(angle0, 0.5f, normal0);
			const SceneVertex bottom1 = MakeVertex(angle1, -0.5f, normal1);
			const SceneVertex top1 = MakeVertex(angle1, 0.5f, normal1);
			mesh.vertices.insert(mesh.vertices.end(), { bottom0, top0, top1, bottom0, top1, bottom1 });

			const SceneVertex bottomCenter{ { 0.0f, -0.5f, 0.0f }, kDefaultColor, { 0.0f, -1.0f, 0.0f } };
			const SceneVertex bottomCap0 = MakeVertex(angle0, -0.5f, { 0.0f, -1.0f, 0.0f });
			const SceneVertex bottomCap1 = MakeVertex(angle1, -0.5f, { 0.0f, -1.0f, 0.0f });
			mesh.vertices.insert(mesh.vertices.end(), { bottomCenter, bottomCap1, bottomCap0 });

			const SceneVertex topCenter{ { 0.0f, 0.5f, 0.0f }, kDefaultColor, { 0.0f, 1.0f, 0.0f } };
			const SceneVertex topCap0 = MakeVertex(angle0, 0.5f, { 0.0f, 1.0f, 0.0f });
			const SceneVertex topCap1 = MakeVertex(angle1, 0.5f, { 0.0f, 1.0f, 0.0f });
			mesh.vertices.insert(mesh.vertices.end(), { topCenter, topCap0, topCap1 });
		}

		return mesh;
	}

	MeshData CreatePlaneMesh()
	{
		MeshData mesh;
		constexpr float halfExtent = 0.5f;
		constexpr FMath::Vector3 normal{ 0.0f, 1.0f, 0.0f };
		mesh.vertices =
		{
			{ { -halfExtent, 0.0f, -halfExtent }, kDefaultColor, normal },
			{ {  halfExtent, 0.0f, -halfExtent }, kDefaultColor, normal },
			{ {  halfExtent, 0.0f,  halfExtent }, kDefaultColor, normal },
			{ { -halfExtent, 0.0f, -halfExtent }, kDefaultColor, normal },
			{ {  halfExtent, 0.0f,  halfExtent }, kDefaultColor, normal },
			{ { -halfExtent, 0.0f,  halfExtent }, kDefaultColor, normal }
		};
		return mesh;
	}

	MeshData CreateTorusMesh(uint32_t majorSegments, uint32_t minorSegments)
	{
		majorSegments = std::max(majorSegments, 3u);
		minorSegments = std::max(minorSegments, 3u);

		MeshData mesh;
		constexpr float majorRadius = 0.36f;
		constexpr float minorRadius = 0.14f;
		mesh.vertices.reserve(static_cast<size_t>(majorSegments) * minorSegments * 6);

		auto MakeVertex = [&](float majorAngle, float minorAngle)
		{
			const float cosMajor = std::cos(majorAngle);
			const float sinMajor = std::sin(majorAngle);
			const float cosMinor = std::cos(minorAngle);
			const float sinMinor = std::sin(minorAngle);
			const FMath::Vector3 normal{ cosMinor * cosMajor, cosMinor * sinMajor, sinMinor };
			const FMath::Vector3 position{
				(majorRadius + minorRadius * cosMinor) * cosMajor,
				(majorRadius + minorRadius * cosMinor) * sinMajor,
				minorRadius * sinMinor
			};
			return SceneVertex{ position, kDefaultColor, normal };
		};

		for (uint32_t major = 0; major < majorSegments; ++major)
		{
			const float major0 = kTwoPi * static_cast<float>(major) / static_cast<float>(majorSegments);
			const float major1 = kTwoPi * static_cast<float>(major + 1) / static_cast<float>(majorSegments);
			for (uint32_t minor = 0; minor < minorSegments; ++minor)
			{
				const float minor0 = kTwoPi * static_cast<float>(minor) / static_cast<float>(minorSegments);
				const float minor1 = kTwoPi * static_cast<float>(minor + 1) / static_cast<float>(minorSegments);
				const SceneVertex a = MakeVertex(major0, minor0);
				const SceneVertex b = MakeVertex(major1, minor0);
				const SceneVertex c = MakeVertex(major1, minor1);
				const SceneVertex d = MakeVertex(major0, minor1);
				mesh.vertices.insert(mesh.vertices.end(), { a, b, c, a, c, d });
			}
		}

		return mesh;
	}

	BuiltinMeshArray CreateBuiltinMeshes()
	{
		return {
			CreateCubeMesh(),
			CreateSphereMesh(),
			CreateCylinderMesh(),
			CreatePlaneMesh(),
			CreateTorusMesh()
		};
	}
}
