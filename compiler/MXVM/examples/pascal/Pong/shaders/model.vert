#version 450

layout(location = 0) in vec3 position;
layout(location = 1) in vec2 uv;
layout(location = 2) in vec3 normal;

layout(binding = 1) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} ubo;

layout(location = 0) out vec2 texCoord;
layout(location = 1) out vec3 surfaceNormal;
layout(location = 2) out vec3 tint;
layout(location = 3) out vec3 viewPosition;
layout(location = 4) out vec3 barycentric;
layout(location = 5) flat out int wireframe;

void main() {
    int mode = int(ubo.fx.w);
    wireframe = mode / 4;
    int shape = mode % 4;

    float sx = sin(ubo.fx.x), cx = cos(ubo.fx.x);
    float sy = sin(ubo.fx.y), cy = cos(ubo.fx.y);
    mat3 board = mat3(1, 0, 0, 0, cx, sx, 0, -sx, cx) *
                 mat3(cy, 0, -sy, 0, 1, 0, sy, 0, cy);
    vec3 scale = shape == 3 ? vec3(0.005) : vec3(0.1, 0.4, 0.1);
    vec3 world = (ubo.model * vec4(position * scale, 1.0)).xyz;
    vec4 eye = ubo.view * vec4(board * world, 1.0);
    texCoord = uv;
    surfaceNormal = normalize(mat3(ubo.model) * (normal / scale));
    viewPosition = world;
    tint = shape == 1 ? vec3(0.3, 0.6, 1.0) :
           shape == 2 ? vec3(1.0, 0.3, 0.3) : vec3(1.0);
    // Only U is invariant across the OBJ loaders. WebGL flips V.
    barycentric = uv.x > 0.75 ? vec3(1, 0, 0) :
                  uv.x > 0.25 ? vec3(0, 1, 0) : vec3(0, 0, 1);
    gl_Position = ubo.proj * eye;
}
