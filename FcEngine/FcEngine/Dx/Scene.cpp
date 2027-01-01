#include "Scene.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

using namespace DirectX;

namespace FDX
{
	GameObject::GameObject(std::wstring name)
		: m_name(std::move(name))
	{
		if (m_name.empty())
		{
			throw std::invalid_argument("GameObject name cannot be empty.");
		}
	}

	void GameObject::SetRenderable(
		ModelId model,
		const XMFLOAT4& tint,
		const XMFLOAT4& material,
		float rotationSpeed)
	{
		if (static_cast<unsigned int>(model) >= static_cast<unsigned int>(ModelId::Count))
		{
			throw std::invalid_argument("GameObject model ID is invalid.");
		}

		m_model = model;
		m_tint = tint;
		m_material = material;
		m_rotationSpeed = rotationSpeed;
		m_hasRenderable = true;
	}

	void GameObject::SetPointLight(const XMFLOAT3& color, float intensity, float radius)
	{
		m_pointLight.color = color;
		m_pointLight.intensity = intensity;
		m_pointLight.radius = radius;
		m_hasPointLight = true;
	}

	GameObject& GameObject::AddChild(std::unique_ptr<GameObject> child)
	{
		if (!child)
		{
			throw std::invalid_argument("GameObject child cannot be null.");
		}

		m_children.push_back(std::move(child));
		return *m_children.back();
	}

	void GameObject::Render(RenderQueue& queue, const XMMATRIX& parentWorld, float elapsedSeconds) const
	{
		const XMMATRIX world = GetWorldMatrix(parentWorld, elapsedSeconds);

		if (m_hasRenderable)
		{
			RenderItem item;
			item.model = m_model;
			item.tint = m_tint;
			item.material = m_material;
			XMStoreFloat4x4(&item.world, world);
			queue.items.push_back(item);
		}

		for (const std::unique_ptr<GameObject>& child : m_children)
		{
			child->Render(queue, world, elapsedSeconds);
		}
	}

	void GameObject::CollectPointLights(
		std::vector<PointLight>& lights,
		const XMMATRIX& parentWorld,
		float elapsedSeconds) const
	{
		const XMMATRIX world = GetWorldMatrix(parentWorld, elapsedSeconds);
		if (m_hasPointLight)
		{
			PointLight light = m_pointLight;
			XMFLOAT4X4 worldMatrix;
			XMStoreFloat4x4(&worldMatrix, world);
			light.position = { worldMatrix._41, worldMatrix._42, worldMatrix._43 };
			lights.push_back(light);
		}

		for (const std::unique_ptr<GameObject>& child : m_children)
		{
			child->CollectPointLights(lights, world, elapsedSeconds);
		}
	}

	XMMATRIX GameObject::GetWorldMatrix(const XMMATRIX& parentWorld, float elapsedSeconds) const
	{
		const XMVECTOR scale = XMVectorSet(transform.scale.x, transform.scale.y, transform.scale.z, 0.0f);
		const XMVECTOR translation = XMVectorSet(transform.position.x, transform.position.y, transform.position.z, 0.0f);
		const XMMATRIX rotation = XMMatrixRotationRollPitchYaw(
			transform.rotation.x,
			transform.rotation.y + elapsedSeconds * m_rotationSpeed,
			transform.rotation.z);
		return XMMatrixScalingFromVector(scale) * rotation *
			XMMatrixTranslationFromVector(translation) * parentWorld;
	}

	const std::wstring& GameObject::GetName() const
	{
		return m_name;
	}

	void RenderQueue::SortForBatching()
	{
		std::stable_sort(items.begin(), items.end(), [](const RenderItem& left, const RenderItem& right)
		{
			return static_cast<unsigned int>(left.model) < static_cast<unsigned int>(right.model);
		});
	}

	void Scene::Render(RenderQueue& queue, float elapsedSeconds) const
	{
		const XMMATRIX identity = XMMatrixIdentity();
		for (const std::unique_ptr<GameObject>& root : m_rootObjects)
		{
			root->Render(queue, identity, elapsedSeconds);
		}
	}

	GameObject& Scene::AddRoot(std::unique_ptr<GameObject> root)
	{
		if (!root)
		{
			throw std::invalid_argument("Scene root cannot be null.");
		}

		m_rootObjects.push_back(std::move(root));
		return *m_rootObjects.back();
	}

	void Scene::CollectPointLights(std::vector<PointLight>& lights, float elapsedSeconds) const
	{
		lights.clear();
		const XMMATRIX identity = XMMatrixIdentity();
		for (const std::unique_ptr<GameObject>& root : m_rootObjects)
		{
			root->CollectPointLights(lights, identity, elapsedSeconds);
		}
	}

	Scene CreateDefaultScene()
	{
		Scene scene;
		scene.keyLightDirectionIntensity = { -0.45f, 0.82f, -0.35f, 0.58f };
		scene.keyLightColor = { 1.0f, 0.92f, 0.80f, 1.0f };
		scene.fillLightDirectionIntensity = { 0.65f, 0.35f, 0.55f, 0.16f };
		scene.fillLightColor = { 0.52f, 0.72f, 1.0f, 1.0f };
		const PointLight pointLights[] =
		{
			{ { -2.2f, 1.65f, 0.25f }, { 1.0f, 0.22f, 0.055f }, 15.0f, 5.8f },
			{ { 0.0f, 1.9f, 1.55f }, { 0.055f, 0.42f, 1.0f }, 17.0f, 6.2f },
			{ { 2.2f, 1.65f, 0.25f }, { 1.0f, 0.045f, 0.28f }, 15.0f, 5.8f }
		};

		std::unique_ptr<GameObject> sceneRoot(new GameObject(L"Scene Root"));
		std::unique_ptr<GameObject> cube(new GameObject(L"Blue Cube"));
		cube->transform.position = { -2.2f, -0.55f, 0.0f };
		cube->transform.scale = { 1.2f, 1.2f, 1.2f };
		cube->SetRenderable(ModelId::Cube, { 0.28f, 0.58f, 1.0f, 1.0f }, { 0.24f, 0.22f, 0.0f, 0.0f }, 0.22f);
		sceneRoot->AddChild(std::move(cube));

		std::unique_ptr<GameObject> sphere(new GameObject(L"Amber Sphere"));
		sphere->transform.position = { 0.0f, -0.05f, 0.0f };
		sphere->transform.scale = { 1.1f, 1.1f, 1.1f };
		sphere->SetRenderable(ModelId::Sphere, { 1.0f, 0.34f, 0.12f, 1.0f }, { 0.32f, 0.08f, 0.0f, 0.0f }, -0.16f);
		sceneRoot->AddChild(std::move(sphere));

		std::unique_ptr<GameObject> cylinder(new GameObject(L"Teal Cylinder"));
		cylinder->transform.position = { 2.2f, -0.45f, 0.0f };
		cylinder->transform.scale = { 1.0f, 1.4f, 1.0f };
		cylinder->SetRenderable(ModelId::Cylinder, { 0.28f, 0.92f, 0.72f, 1.0f }, { 0.20f, 0.52f, 0.0f, 0.0f }, 0.18f);
		sceneRoot->AddChild(std::move(cylinder));

		std::unique_ptr<GameObject> torus(new GameObject(L"Blue Torus"));
		torus->transform.position = { 0.0f, 0.15f, 2.25f };
		torus->transform.scale = { 1.15f, 1.15f, 1.15f };
		torus->SetRenderable(ModelId::Torus, { 0.32f, 0.56f, 1.0f, 1.0f }, { 0.16f, 0.72f, 0.0f, 0.0f }, 0.12f);
		sceneRoot->AddChild(std::move(torus));

		for (const PointLight& light : pointLights)
		{
			std::unique_ptr<GameObject> lightMarker(new GameObject(L"Point Light"));
			lightMarker->transform.position = light.position;
			lightMarker->transform.scale = { 0.17f, 0.17f, 0.17f };
			lightMarker->SetPointLight(light.color, light.intensity, light.radius);
			lightMarker->SetRenderable(
				ModelId::Sphere,
				{ light.color.x, light.color.y, light.color.z, 1.0f },
				{ 0.25f, 0.0f, 5.0f, 0.0f });
			sceneRoot->AddChild(std::move(lightMarker));
		}

		std::unique_ptr<GameObject> floor(new GameObject(L"Floor"));
		floor->SetRenderable(ModelId::Floor, { 1.0f, 1.0f, 1.0f, 1.0f }, { 0.82f, 0.0f, 0.0f, 0.0f });
		sceneRoot->AddChild(std::move(floor));
		scene.AddRoot(std::move(sceneRoot));
		return scene;
	}
}
