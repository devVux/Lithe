#version 450
#extension GL_EXT_nonuniform_qualifier: enable

layout(location = 1) flat in uint vMaterialIndex;
layout(location = 2) in vec3 vNormal;
layout(location = 3) in vec2 vTextureCoord;

layout(location = 0) out vec4 outColor;

// Set 0 - Global/Per frame
layout(set = 0, binding = 0) uniform sampler globalSampler;
layout(set = 0, binding = 1) uniform texture2D textures[];

// Set 1 - Per material
struct MaterialData {
	vec4 color;
	uint diffuseTextureID;
	uint specularTextureID;
	uint normalTextureID;
	uint roughnessTextureID;
};

layout(std430, set = 1, binding = 0) readonly buffer MaterialBuffer {
	MaterialData materials[];
};


struct LightData {
	vec3 source;
	vec4 color;
	uint pad;
};


layout(std430, set = 1, binding = 1) readonly buffer LightBuffer {
	LightData lights[];
};



void main() {
	MaterialData mat = materials[vMaterialIndex];

	LightData light = lights[0];

	vec4 diffuse = texture(sampler2D(textures[nonuniformEXT(mat.diffuseTextureID)], globalSampler), vTextureCoord);
	float diffuseStrength = max(0.0, dot(normalize(light.source - gl_FragCoord.xyz), vNormal));

	outColor = vec4(0.5) + diffuse * diffuseStrength * light.color;
}
