#pragma once

#include <DirectXMath.h>
#include <memory>
#include <string>
#include <vector>

namespace FDX
{
	enum class ModelId : unsigned int
	{
		Cube,
		Sphere,
		Cylinder,
		Floor,
		Torus,
		Count
	};

	struct Transform
	{
		DirectX::XMFLOAT3 position = {};
		DirectX::XMFLOAT3 rotation = {};
		DirectX::XMFLOAT3 scale = { 1.0f, 1.0f, 1.0f };
	};

	struct RenderItem
	{
		ModelId model;
		DirectX::XMFLOAT4X4 world;
		DirectX::XMFLOAT4 tint;
		DirectX::XMFLOAT4 material;
	};

	struct RenderQueue
	{
		std::vector<RenderItem> items;

		void SortForBatching();
	};

	struct PointLight
	{
		DirectX::XMFLOAT3 position;
		DirectX::XMFLOAT3 color;
		float intensity;
		float radius;
	};

	class GameObject
	{
	public:
		explicit GameObject(std::wstring name);

		void SetRenderable(
			ModelId model,
			const DirectX::XMFLOAT4& tint,
			const DirectX::XMFLOAT4& material,
			float rotationSpeed = 0.0f);
		void SetPointLight(const DirectX::XMFLOAT3& color, float intensity, float radius);
		GameObject& AddChild(std::unique_ptr<GameObject> child);
		void Render(RenderQueue& queue, const DirectX::XMMATRIX& parentWorld, float elapsedSeconds) const;
		void CollectPointLights(
			std::vector<PointLight>& lights,
			const DirectX::XMMATRIX& parentWorld,
			float elapsedSeconds) const;
		const std::wstring& GetName() const;

		Transform transform;

	private:
		DirectX::XMMATRIX GetWorldMatrix(const DirectX::XMMATRIX& parentWorld, float elapsedSeconds) const;

		std::wstring m_name;
		ModelId m_model = ModelId::Cube;
		DirectX::XMFLOAT4 m_tint = { 1.0f, 1.0f, 1.0f, 1.0f };
		DirectX::XMFLOAT4 m_material = {};
		PointLight m_pointLight = {};
		float m_rotationSpeed = 0.0f;
		bool m_hasRenderable = false;
		bool m_hasPointLight = false;
		std::vector<std::unique_ptr<GameObject>> m_children;
	};

	struct Scene
	{
		DirectX::XMFLOAT4 keyLightDirectionIntensity;
		DirectX::XMFLOAT4 keyLightColor;
		DirectX::XMFLOAT4 fillLightDirectionIntensity;
		DirectX::XMFLOAT4 fillLightColor;

		GameObject& AddRoot(std::unique_ptr<GameObject> root);
		void Render(RenderQueue& queue, float elapsedSeconds) const;
		void CollectPointLights(std::vector<PointLight>& lights, float elapsedSeconds) const;

	private:
		std::vector<std::unique_ptr<GameObject>> m_rootObjects;
	};

	struct SceneLightConstants
	{
		DirectX::XMFLOAT4 keyLightDirectionIntensity;
		DirectX::XMFLOAT4 keyLightColor;
		DirectX::XMFLOAT4 fillLightDirectionIntensity;
		DirectX::XMFLOAT4 fillLightColor;
		DirectX::XMFLOAT4 pointLightPositionIntensity[3];
		DirectX::XMFLOAT4 pointLightColorRadius[3];
	};

	Scene CreateDefaultScene();
}
