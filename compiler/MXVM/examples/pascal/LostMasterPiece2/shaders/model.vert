#version 450
layout(location=0) in vec3 position;
layout(location=1) in vec2 uv;
layout(location=2) in vec3 normal;
layout(binding=1) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} ubo;
layout(location=0) out vec2 tc;
layout(location=1) out vec3 surface;
layout(location=2) out vec3 world;
void main() {
    vec3 c = cos(ubo.fx.xyz), s = sin(ubo.fx.xyz);
    mat3 rotation = mat3(1,0,0,0,c.x,s.x,0,-s.x,c.x) *
                    mat3(c.y,0,-s.y,0,1,0,s.y,0,c.y) *
                    mat3(c.z,s.z,0,-s.z,c.z,0,0,0,1);
    tc = vec2(uv.x, ubo.proj[1][1] < 0.0 ? 1.0 - uv.y : uv.y);
    surface = rotation * mat3(ubo.model) * normal;
    world = rotation * (ubo.model * vec4(position, 1.0)).xyz;
    gl_Position = ubo.proj * ubo.view * vec4(world, 1.0);
}
