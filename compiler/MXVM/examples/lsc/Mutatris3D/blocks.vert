#version 450
layout(location = 0) in vec3 position;
layout(location = 2) in vec3 normal;
layout(binding = 1) uniform Camera {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} camera;

layout(location = 0) out vec3 local;
layout(location = 1) out vec3 lightNormal;
layout(location = 2) flat out int code;

void main() {
    int slot = int(floor(position.x + 0.5));
    int packedCells = int(camera.fx[slot / 4]);
    code = (packedCells >> (5 * (slot % 4))) & 31;
    local = position - vec3(float(slot), 0, 0);
    vec3 p = position;
    if (code >= 8 && code < 16)
        p.z = local.z * 0.04 - 0.445;
    if (code >= 16)
        p.z += 0.2;
    if (code >= 24) {
        float fade = float(int(camera.fx.x) >> 20) / 15.;
        p -= local * (1. - smoothstep(0., .82, fade));
        p.z += .6 * (1. - fade);
    }
    // Board strips carry a grid-local origin and a front/back sign.
    // Menu cubes and the next piece use ordinary model transforms (z = 0).
    float face = camera.model[3].z;
    vec3 world;
    if (face != 0.) {
        p.xy += camera.model[3].xy;
        p.z *= face;
        lightNormal = normalize(mat3(camera.model) * vec3(normal.xy, normal.z * face));
        world = mat3(camera.model) * p;
    } else {
        lightNormal = normalize(mat3(camera.model) * normal);
        world = (camera.model * vec4(p, 1)).xyz;
    }
    gl_Position = camera.proj * camera.view * vec4(world, 1);
    if (code == 0)
        gl_Position = vec4(2, 2, 2, 1);
}
