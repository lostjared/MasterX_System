#version 450
layout(location = 0) in vec3 inPosition;
layout(location = 2) in vec3 inNormal;
layout(binding = 1) uniform Camera {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} camera;

layout(location = 0) out vec3 normal;
layout(location = 1) out vec4 paint;

void main() {
    mat4 transform = camera.view * camera.model;
    vec3 front = normalize(-transform[3].xyz);
    vec3 right = normalize(cross(vec3(0, 1, 0), front));
    vec3 n = normalize(mat3(transform) * inNormal);
    normal = vec3(dot(right, n), dot(cross(front, right), n), dot(front, n));
    paint = camera.fx;
    gl_Position = camera.proj * transform * vec4(inPosition, 1);
}
