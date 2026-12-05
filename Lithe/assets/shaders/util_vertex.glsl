#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec3 inColor;

layout(location = 0) out vec3 vColor;

layout(set = 0, binding = 0) uniform CameraUBO {
	mat4 viewProjection;
};

void main() {
    gl_Position = viewProjection * vec4(inPosition, 1.0);
	vColor = inColor;
}
