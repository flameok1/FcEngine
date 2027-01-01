#include "Model.h"

#include <cmath>
#include <fstream>
#include <sstream>

using FMath::Vector3; using FMath::Vector4;

namespace FcEngine::Core
{
	MeshData CreateCubeMesh()
	{
		MeshData mesh;
		const Vector4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		const Vector3 normals[] = { {0,0,-1}, {0,0,1}, {-1,0,0}, {1,0,0}, {0,1,0}, {0,-1,0} };
		const Vector3 positions[6][4] = {
			{{-1,-1,-1},{-1,1,-1},{1,1,-1},{1,-1,-1}}, {{1,-1,1},{1,1,1},{-1,1,1},{-1,-1,1}},
			{{-1,-1,1},{-1,1,1},{-1,1,-1},{-1,-1,-1}}, {{1,-1,-1},{1,1,-1},{1,1,1},{1,-1,1}},
			{{-1,1,-1},{-1,1,1},{1,1,1},{1,1,-1}}, {{-1,-1,1},{-1,-1,-1},{1,-1,-1},{1,-1,1}}
		};
		mesh.vertices.reserve(36);
		for (size_t face = 0; face < 6; ++face)
		{
			const size_t indices[] = { 0, 1, 2, 0, 2, 3 };
			for (size_t index : indices)
				mesh.vertices.push_back({ positions[face][index], color, normals[face] });
		}
		return mesh;
	}

	bool LoadObjMesh(const std::string& filePath, const Vector4& color, MeshData& outMesh)
	{
		std::ifstream file(filePath);
		if (!file)
		{
			return false;
		}

		std::vector<Vector3> positions;
		std::vector<Vector3> facePositions;
		std::string line;
		while (std::getline(file, line))
		{
			std::istringstream stream(line);
			std::string prefix;
			stream >> prefix;
			if (prefix == "v")
			{
				float x = 0.0f, y = 0.0f, z = 0.0f;
				stream >> x >> y >> z;
				positions.push_back({ x, y, z });
			}
			else if (prefix == "f")
			{
				std::vector<uint32_t> indices;
				std::string faceIndex;
				while (stream >> faceIndex)
				{
					const size_t slash = faceIndex.find('/');
					const std::string positionIndex =
						slash == std::string::npos ? faceIndex : faceIndex.substr(0, slash);
					const int index = std::stoi(positionIndex);
					indices.push_back(index > 0
						? static_cast<uint32_t>(index - 1)
						: static_cast<uint32_t>(positions.size() + index));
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

		outMesh.vertices.clear();
		outMesh.indices.clear();
		outMesh.vertices.reserve(facePositions.size());
		for (size_t i = 0; i + 2 < facePositions.size(); i += 3)
		{
            const Vector3 a=facePositions[i], b=facePositions[i+1], c=facePositions[i+2];
            const float nx=-((b.y-a.y)*(c.z-a.z)-(b.z-a.z)*(c.y-a.y));
            const float ny=-((b.z-a.z)*(c.x-a.x)-(b.x-a.x)*(c.z-a.z));
            const float nz=-((b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x));
            const float length=std::sqrt(nx*nx+ny*ny+nz*nz);
            const Vector3 faceNormalFloat{nx/length,ny/length,nz/length};
			outMesh.vertices.push_back({ facePositions[i], color, faceNormalFloat });
			outMesh.vertices.push_back({ facePositions[i + 1], color, faceNormalFloat });
			outMesh.vertices.push_back({ facePositions[i + 2], color, faceNormalFloat });
		}

		return !outMesh.vertices.empty();
	}

	MeshData CreateCubeMesh()
	{
		MeshData mesh;
		const Vector4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		const Vector3 normals[] =
		{
			{ 0, 0, -1 }, { 0, 0, 1 }, { -1, 0, 0 },
			{ 1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }
		};
		const Vector3 positions[6][4] =
		{
			{ { -1,-1,-1 }, { -1, 1,-1 }, { 1, 1,-1 }, { 1,-1,-1 } },
			{ { 1,-1, 1 }, { 1, 1, 1 }, { -1, 1, 1 }, { -1,-1, 1 } },
			{ { -1,-1, 1 }, { -1, 1, 1 }, { -1, 1,-1 }, { -1,-1,-1 } },
			{ { 1,-1,-1 }, { 1, 1,-1 }, { 1, 1, 1 }, { 1,-1, 1 } },
			{ { -1, 1,-1 }, { -1, 1, 1 }, { 1, 1, 1 }, { 1, 1,-1 } },
			{ { -1,-1, 1 }, { -1,-1,-1 }, { 1,-1,-1 }, { 1,-1, 1 } }
		};

		mesh.vertices.reserve(36);
		for (size_t face = 0; face < 6; ++face)
		{
			for (size_t index : { 0u, 1u, 2u, 0u, 2u, 3u })
				mesh.vertices.push_back({ positions[face][index], color, normals[face] });
		}
		return mesh;
	}

	MeshData CreateSphereMesh(uint32_t stacks, uint32_t slices)
	{
		MeshData mesh;
		const Vector4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		mesh.vertices.reserve(static_cast<size_t>(stacks) * slices * 6);

		auto MakeVertex = [&](float theta, float phi)
		{
			const float sinTheta = sinf(theta);
			Vector3 normal = { sinTheta * cosf(phi), cosf(theta), sinTheta * sinf(phi) };
			return SceneVertex{ normal, color, normal };
		};

		for (uint32_t stack = 0; stack < stacks; ++stack)
		{
			const float theta0 = 3.14159265358979323846f * static_cast<float>(stack) / stacks;
			const float theta1 = 3.14159265358979323846f * static_cast<float>(stack + 1) / stacks;
			for (uint32_t slice = 0; slice < slices; ++slice)
			{
				const float phi0 = 6.28318530717958647692f * static_cast<float>(slice) / slices;
				const float phi1 = 6.28318530717958647692f * static_cast<float>(slice + 1) / slices;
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
		MeshData mesh;
		const Vector4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		mesh.vertices.reserve(static_cast<size_t>(slices) * 12);

		auto MakeVertex = [&](float angle, float y, const Vector3& normal)
		{
			Vector3 position = { 0.5f * cosf(angle), y, 0.5f * sinf(angle) };
			return SceneVertex{ position, color, normal };
		};

		for (uint32_t slice = 0; slice < slices; ++slice)
		{
			const float angle0 = 6.28318530717958647692f * static_cast<float>(slice) / slices;
			const float angle1 = 6.28318530717958647692f * static_cast<float>(slice + 1) / slices;
			const Vector3 normal0 = { cosf(angle0), 0.0f, sinf(angle0) };
			const Vector3 normal1 = { cosf(angle1), 0.0f, sinf(angle1) };
			const SceneVertex bottom0 = MakeVertex(angle0, -0.5f, normal0);
			const SceneVertex top0 = MakeVertex(angle0, 0.5f, normal0);
			const SceneVertex bottom1 = MakeVertex(angle1, -0.5f, normal1);
			const SceneVertex top1 = MakeVertex(angle1, 0.5f, normal1);
			mesh.vertices.insert(mesh.vertices.end(), { bottom0, top0, top1, bottom0, top1, bottom1 });

			const SceneVertex bottomCenter = { { 0.0f, -0.5f, 0.0f }, color, { 0.0f, -1.0f, 0.0f } };
			mesh.vertices.insert(mesh.vertices.end(), { bottomCenter, bottom1, bottom0 });
			const SceneVertex topCenter = { { 0.0f, 0.5f, 0.0f }, color, { 0.0f, 1.0f, 0.0f } };
			mesh.vertices.insert(mesh.vertices.end(), { topCenter, top0, top1 });
		}

		return mesh;
	}

	MeshData CreateTorusMesh(uint32_t majorSegments, uint32_t minorSegments)
	{
		MeshData mesh;
		const float majorRadius = 0.72f;
		const float minorRadius = 0.20f;
		const Vector4 color = { 1.0f, 1.0f, 1.0f, 1.0f };
		mesh.vertices.reserve(static_cast<size_t>(majorSegments) * minorSegments * 6);

		auto MakeVertex = [&](float majorAngle, float minorAngle)
		{
			const float cosMajor = cosf(majorAngle);
			const float sinMajor = sinf(majorAngle);
			const float cosMinor = cosf(minorAngle);
			const float sinMinor = sinf(minorAngle);
			const Vector3 normal = { cosMinor * cosMajor, cosMinor * sinMajor, sinMinor };
			const Vector3 position = {
				(majorRadius + minorRadius * cosMinor) * cosMajor,
				(majorRadius + minorRadius * cosMinor) * sinMajor,
				minorRadius * sinMinor
			};
			return SceneVertex{ position, color, normal };
		};

		for (uint32_t major = 0; major < majorSegments; ++major)
		{
			const float major0 = 6.28318530717958647692f * static_cast<float>(major) / majorSegments;
			const float major1 = 6.28318530717958647692f * static_cast<float>(major + 1) / majorSegments;
			for (uint32_t minor = 0; minor < minorSegments; ++minor)
			{
				const float minor0 = 6.28318530717958647692f * static_cast<float>(minor) / minorSegments;
				const float minor1 = 6.28318530717958647692f * static_cast<float>(minor + 1) / minorSegments;
				const SceneVertex a = MakeVertex(major0, minor0);
				const SceneVertex b = MakeVertex(major1, minor0);
				const SceneVertex c = MakeVertex(major1, minor1);
				const SceneVertex d = MakeVertex(major0, minor1);
				mesh.vertices.insert(mesh.vertices.end(), { a, b, c, a, c, d });
			}
		}

		return mesh;
	}

	MeshData CreateFloorMesh(float halfExtent, float floorHeight)
	{
		MeshData mesh;
		const Vector4 floorColor = { 0.035f, 0.055f, 0.085f, 1.0f };
		const Vector3 floorNormal = { 0.0f, 1.0f, 0.0f };
		mesh.vertices =
		{
			{ { -halfExtent, floorHeight, -halfExtent }, floorColor, floorNormal },
			{ {  halfExtent, floorHeight, -halfExtent }, floorColor, floorNormal },
			{ {  halfExtent, floorHeight,  halfExtent }, floorColor, floorNormal },
			{ { -halfExtent, floorHeight, -halfExtent }, floorColor, floorNormal },
			{ {  halfExtent, floorHeight,  halfExtent }, floorColor, floorNormal },
			{ { -halfExtent, floorHeight,  halfExtent }, floorColor, floorNormal }
		};
		return mesh;
	}

<<<<<<< HEAD
	BuiltinMeshArray CreateBuiltinMeshes()
	{
		return { CreateCubeMesh(), CreateSphereMesh(), CreateCylinderMesh(), CreateFloorMesh(), CreateTorusMesh() };
=======
	std::vector<MeshData> CreateBuiltinMeshes()
	{
		// Keep this order aligned with ModelId in Scene.h.
		return {
			CreateCubeMesh(),
			CreateSphereMesh(),
			CreateCylinderMesh(),
			CreateFloorMesh(),
			CreateTorusMesh()
		};
>>>>>>> Mac
	}
}
