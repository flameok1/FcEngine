#pragma once

#include "Math.h"
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace FcEngine::Core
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
		FMath::Vector3 position = {};
		FMath::Vector3 rotation = {};
		FMath::Vector3 scale = { 1.0f, 1.0f, 1.0f };
	};

	struct RenderItem
	{
		ModelId model;
		FMath::Matrix4 world;
		FMath::Vector4 tint;
		FMath::Vector4 material;
	};

	struct RenderQueue
	{
		std::vector<RenderItem> items;

		void SortForBatching();
	};

	struct PointLight
	{
		FMath::Vector3 position;
		FMath::Vector3 color;
		float intensity;
		float radius;
	};

	class GameObject
	{
	public:
		explicit GameObject(std::string name);

		void SetRenderable(
			ModelId model,
			const FMath::Vector4& tint,
			const FMath::Vector4& material,
			float rotationSpeed = 0.0f);
		void SetPointLight(const FMath::Vector3& color, float intensity, float radius);
		GameObject& AddChild(std::unique_ptr<GameObject> child);
		void Render(RenderQueue& queue, const FMath::Matrix4& parentWorld, float elapsedSeconds) const;
		void CollectPointLights(
			std::vector<PointLight>& lights,
			const FMath::Matrix4& parentWorld,
			float elapsedSeconds) const;
		const std::string& GetName() const;
        uint64_t GetId() const { return m_id; }
        const std::vector<std::unique_ptr<GameObject>>& GetChildren() const { return m_children; }
        ModelId GetModel() const { return m_model; }
        const FMath::Vector4& GetTint() const { return m_tint; }
        const FMath::Vector4& GetMaterial() const { return m_material; }
        bool HasRenderable() const { return m_hasRenderable; }
        bool HasPointLight() const { return m_hasPointLight; }
        const PointLight& GetPointLight() const { return m_pointLight; }

		Transform transform;

	private:
		FMath::Matrix4 GetWorldMatrix(const FMath::Matrix4& parentWorld, float elapsedSeconds) const;

		uint64_t m_id;
        std::string m_name;
		ModelId m_model = ModelId::Cube;
		FMath::Vector4 m_tint = { 1.0f, 1.0f, 1.0f, 1.0f };
		FMath::Vector4 m_material = {};
		PointLight m_pointLight = {};
		float m_rotationSpeed = 0.0f;
		bool m_hasRenderable = false;
		bool m_hasPointLight = false;
		std::vector<std::unique_ptr<GameObject>> m_children;
	};

	struct Scene
	{
		FMath::Vector4 keyLightDirectionIntensity;
		FMath::Vector4 keyLightColor;
		FMath::Vector4 fillLightDirectionIntensity;
		FMath::Vector4 fillLightColor;

		GameObject& AddRoot(std::unique_ptr<GameObject> root);
        const std::vector<std::unique_ptr<GameObject>>& GetRoots() const { return m_rootObjects; }
		void Render(RenderQueue& queue, float elapsedSeconds) const;
		void CollectPointLights(std::vector<PointLight>& lights, float elapsedSeconds) const;

	private:
		std::vector<std::unique_ptr<GameObject>> m_rootObjects;
	};

	struct SceneLightConstants
	{
		FMath::Vector4 keyLightDirectionIntensity;
		FMath::Vector4 keyLightColor;
		FMath::Vector4 fillLightDirectionIntensity;
		FMath::Vector4 fillLightColor;
		FMath::Vector4 pointLightPositionIntensity[3];
		FMath::Vector4 pointLightColorRadius[3];
	};

	Scene CreateDefaultScene();
}
