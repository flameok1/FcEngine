#include "Scene.h"

#include <algorithm>
#include <atomic>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <utility>

#ifndef FCENGINE_SCENE_DIR
#define FCENGINE_SCENE_DIR "Assets/Scene"
#endif

namespace { std::atomic<uint64_t> nextGameObjectId{1}; }

namespace FcEngine::Core
{
	GameObject::GameObject(std::string name)
		: m_id(nextGameObjectId++), m_name(std::move(name))
	{
		if (m_name.empty())
		{
			throw std::invalid_argument("GameObject name cannot be empty.");
		}
	}

	void GameObject::SetRenderable(
		ModelId model,
		const FMath::Vector4& tint,
		const FMath::Vector4& material,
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

	void GameObject::SetPointLight(const FMath::Vector3& color, float intensity, float radius)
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

	void GameObject::Render(RenderQueue& queue, const FMath::Matrix4& parentWorld, float elapsedSeconds) const
	{
		const FMath::Matrix4 world = GetWorldMatrix(parentWorld, elapsedSeconds);

		if (m_hasRenderable)
		{
			RenderItem item;
			item.model = m_model;
			item.tint = m_tint;
			item.material = m_material;
			item.world = world;
			queue.items.push_back(item);
		}

		for (const std::unique_ptr<GameObject>& child : m_children)
		{
			child->Render(queue, world, elapsedSeconds);
		}
	}

	void GameObject::CollectPointLights(
		std::vector<PointLight>& lights,
		const FMath::Matrix4& parentWorld,
		float elapsedSeconds) const
	{
		const FMath::Matrix4 world = GetWorldMatrix(parentWorld, elapsedSeconds);
		if (m_hasPointLight)
		{
			PointLight light = m_pointLight;
			light.position = { world.m[12], world.m[13], world.m[14] };
			lights.push_back(light);
		}

		for (const std::unique_ptr<GameObject>& child : m_children)
		{
			child->CollectPointLights(lights, world, elapsedSeconds);
		}
	}

	FMath::Matrix4 GameObject::GetWorldMatrix(const FMath::Matrix4& parentWorld, float elapsedSeconds) const
	{
        const auto rotation = FMath::RotationRollPitchYaw(transform.rotation.x,
            transform.rotation.y + elapsedSeconds * m_rotationSpeed, transform.rotation.z);
        return FMath::Multiply(FMath::Multiply(FMath::Multiply(FMath::Scaling(transform.scale), rotation),
            FMath::Translation(transform.position)), parentWorld);
    }

	const std::string& GameObject::GetName() const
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
		const FMath::Matrix4 identity = FMath::Identity();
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
		const FMath::Matrix4 identity = FMath::Identity();
		for (const std::unique_ptr<GameObject>& root : m_rootObjects)
		{
			root->CollectPointLights(lights, identity, elapsedSeconds);
		}
	}

	namespace
	{
		bool TryParseModelId(const std::string& token, ModelId& outModel)
		{
			if (token == "Cube") { outModel = ModelId::Cube; return true; }
			if (token == "Sphere") { outModel = ModelId::Sphere; return true; }
			if (token == "Cylinder") { outModel = ModelId::Cylinder; return true; }
			if (token == "Plane") { outModel = ModelId::Plane; return true; }
			if (token == "Torus") { outModel = ModelId::Torus; return true; }
			return false;
		}

		bool ReadVector3(std::istringstream& stream, FMath::Vector3& outVec)
		{
			return static_cast<bool>(stream >> outVec.x >> outVec.y >> outVec.z);
		}

		bool ReadVector4(std::istringstream& stream, FMath::Vector4& outVec)
		{
			return static_cast<bool>(stream >> outVec.x >> outVec.y >> outVec.z >> outVec.w);
		}

		bool ReadQuotedOrToken(std::istringstream& stream, std::string& outName)
		{
			stream >> std::ws;
			if (stream.peek() == '"')
			{
				stream.get();
				if (!std::getline(stream, outName, '"'))
					return false;
				return !outName.empty();
			}
			return static_cast<bool>(stream >> outName) && !outName.empty();
		}
	}

	bool LoadSceneFromFile(const std::string& filePath, Scene& outScene)
	{
		std::ifstream file(filePath);
		if (!file)
			return false;

		Scene loaded;
		std::vector<std::unique_ptr<GameObject>> objectStack;
		std::string line;

		while (std::getline(file, line))
		{
			if (!line.empty() && line.back() == '\r')
				line.pop_back();

			std::istringstream stream(line);
			std::string keyword;
			if (!(stream >> keyword) || keyword[0] == '#')
				continue;

			if (keyword == "key_light")
			{
				if (!ReadVector4(stream, loaded.keyLightDirectionIntensity) ||
					!ReadVector4(stream, loaded.keyLightColor))
					return false;
			}
			else if (keyword == "fill_light")
			{
				if (!ReadVector4(stream, loaded.fillLightDirectionIntensity) ||
					!ReadVector4(stream, loaded.fillLightColor))
					return false;
			}
			else if (keyword == "object")
			{
				std::string name;
				if (!ReadQuotedOrToken(stream, name))
					return false;
				objectStack.push_back(std::make_unique<GameObject>(std::move(name)));
			}
			else if (keyword == "end")
			{
				if (objectStack.empty())
					return false;
				std::unique_ptr<GameObject> completed = std::move(objectStack.back());
				objectStack.pop_back();
				if (objectStack.empty())
					loaded.AddRoot(std::move(completed));
				else
					objectStack.back()->AddChild(std::move(completed));
			}
			else if (objectStack.empty())
			{
				return false;
			}
			else if (keyword == "position")
			{
				if (!ReadVector3(stream, objectStack.back()->transform.position))
					return false;
			}
			else if (keyword == "rotation")
			{
				if (!ReadVector3(stream, objectStack.back()->transform.rotation))
					return false;
			}
			else if (keyword == "scale")
			{
				if (!ReadVector3(stream, objectStack.back()->transform.scale))
					return false;
			}
			else if (keyword == "renderable")
			{
				std::string modelToken;
				ModelId model = ModelId::Cube;
				FMath::Vector4 tint{};
				FMath::Vector4 material{};
				float rotationSpeed = 0.0f;
				if (!(stream >> modelToken) || !TryParseModelId(modelToken, model) ||
					!ReadVector4(stream, tint) || !ReadVector4(stream, material))
					return false;
				stream >> rotationSpeed;
				objectStack.back()->SetRenderable(model, tint, material, rotationSpeed);
			}
			else if (keyword == "point_light")
			{
				FMath::Vector3 color{};
				float intensity = 0.0f;
				float radius = 0.0f;
				if (!ReadVector3(stream, color) || !(stream >> intensity >> radius))
					return false;
				objectStack.back()->SetPointLight(color, intensity, radius);
			}
			else
			{
				return false;
			}
		}

		if (!objectStack.empty())
			return false;

		outScene = std::move(loaded);
		return true;
	}

	Scene CreateDefaultScene()
	{
		Scene scene;
		const std::string path = std::string(FCENGINE_SCENE_DIR) + "/Demo.scene";
		if (!LoadSceneFromFile(path, scene))
		{
			throw std::runtime_error("Failed to load shared scene asset: " + path);
		}
		return scene;
	}
}
