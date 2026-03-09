#pragma once

#include "IDs.hpp"

#include <glm/glm.hpp>
#include <span>
#include <string>
#include <vector>

namespace Lithe {

enum Primitive : uint8_t {
	TRIANGLE,
	POINT
};

enum CullMode : uint8_t {
	NONE,
	BACK,
	FRONT
};

struct Submesh {
	std::span<glm::vec3> positions;
	std::span<uint32_t>	 indices;
	std::span<glm::vec3> normals;
	std::span<glm::vec2> uvs;
	Primitive			 primitive;
	CullMode			 cullMode;
	MaterialID			 materialID;
};

struct MeshData {
	std::string			   name;
	std::vector<glm::vec3> positions;
	std::vector<uint32_t>  indices;
	std::vector<glm::vec3> normals;
	std::vector<glm::vec2> uvs;
};

struct MaterialData {
	std::string name;
	glm::vec4	color {1.0f};
	TextureID	diffuseTextureID;
	TextureID	specularTextureID;
	TextureID	normalTextureID;
	TextureID	roughnessTextureID;
};

struct TextureData {
	std::string			 name;
	uint32_t			 width;
	uint32_t			 height;
	std::vector<uint8_t> pixels;
};

} // namespace Lithe
