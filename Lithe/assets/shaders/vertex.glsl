#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inNormal;
layout(location = 2) in vec2 inTextureCoord;

layout(location = 1) flat out uint vMaterialIndex;
layout(location = 2) out vec3 vNormal;
layout(location = 3) out vec2 vTextureCoord;


// Set 0 - Global/per frame
layout(set = 0, binding = 0) uniform CameraUBO {
	mat4 viewProjection;
};


// Set 1 - Per material in fragment


// Set 2 - Per object
struct InstanceData {
	uint transformIndex;
	uint materialIndex;
	uint pad[2];
};

layout(std430, set = 2, binding = 0) readonly buffer InstanceBuffer {
	InstanceData instances[];
};

layout(std430, set = 2, binding = 1) readonly buffer TransformBuffer {
	mat4 transforms[];
};


void main() {
	InstanceData instance = instances[gl_InstanceIndex];

    gl_Position = viewProjection * transforms[instance.transformIndex] * vec4(inPosition, 1.0);

	vMaterialIndex = instance.materialIndex;
	vNormal = inNormal;
	vTextureCoord = inTextureCoord;
}
