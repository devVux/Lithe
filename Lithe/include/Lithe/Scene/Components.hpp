#pragma once

#include "IDs.hpp"

#include <glm/glm.hpp>
#include <string>

namespace Lithe {

struct TagComponent {
	std::string value;

	explicit TagComponent(std::string tag = "") : value(std::move(tag)) { }

	~TagComponent() noexcept = default;

	TagComponent(const TagComponent&)			 = default;
	TagComponent(TagComponent&&)				 = default;
	TagComponent& operator=(const TagComponent&) = default;
	TagComponent& operator=(TagComponent&&)		 = default;

	operator auto() const noexcept { return value; };
};

struct RenderComponent {
	bool value;

	explicit RenderComponent(bool value = false) : value(value) { }

	~RenderComponent() noexcept = default;

	RenderComponent(const RenderComponent&)			   = default;
	RenderComponent(RenderComponent&&)				   = default;
	RenderComponent& operator=(const RenderComponent&) = default;
	RenderComponent& operator=(RenderComponent&&)	   = default;

	operator auto() const noexcept { return value; };
};

struct StaticComponent {
	bool value;

	explicit StaticComponent(bool value = true) : value(value) { }

	~StaticComponent() noexcept = default;

	StaticComponent(const StaticComponent&)			   = default;
	StaticComponent(StaticComponent&&)				   = default;
	StaticComponent& operator=(const StaticComponent&) = default;
	StaticComponent& operator=(StaticComponent&&)	   = default;

	operator auto() const noexcept { return value; };
};

struct TransformComponent {
	glm::mat4 value;

	explicit TransformComponent(glm::mat4 value = glm::mat4(1.0f)) : value(value) { }

	~TransformComponent() noexcept = default;

	TransformComponent(const TransformComponent&)			 = default;
	TransformComponent(TransformComponent&&)				 = default;
	TransformComponent& operator=(const TransformComponent&) = default;
	TransformComponent& operator=(TransformComponent&&)		 = default;

	operator auto() const noexcept { return value; };
};

struct MeshComponent {
	MeshID value;

	explicit MeshComponent(MeshID value = MeshID {0}) : value(value) { }

	~MeshComponent() noexcept = default;

	MeshComponent(const MeshComponent&)			   = default;
	MeshComponent(MeshComponent&&)				   = default;
	MeshComponent& operator=(const MeshComponent&) = default;
	MeshComponent& operator=(MeshComponent&&)	   = default;

	operator auto() const noexcept { return value; };
};

struct LightComponent {
	glm::vec3 position;
	glm::vec4 color;

	explicit LightComponent(glm::vec3 pos, glm::vec4 col) : position(pos), color(col) { }

	~LightComponent() noexcept = default;

	LightComponent(const LightComponent&)			 = default;
	LightComponent(LightComponent&&)				 = default;
	LightComponent& operator=(const LightComponent&) = default;
	LightComponent& operator=(LightComponent&&)		 = default;
};

} // namespace Lithe
