#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec2 inTexCoord;
layout(location = 2) in vec3 inNormal;

layout(location = 0) out vec2 fragTexCoord;
layout(location = 1) out vec3 fragNormal;
layout(location = 2) out vec3 fragTint;
layout(location = 3) out vec3 fragWorldPos;

layout(binding = 1) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} ubo;

mat3 pitch(float a) {
    float c = cos(a), s = sin(a);
    return mat3(1,0,0, 0,c,s, 0,-s,c);
}

mat3 yaw(float a) {
    float c = cos(a), s = sin(a);
    return mat3(c,0,-s, 0,1,0, s,0,c);
}

void main() {
    fragTexCoord = inTexCoord;
    if (ubo.fx.w < 0.0) {
        // The WebGL OBJ loader already flips V. The Vulkan loader preserves it.
        if (ubo.proj[1][1] < 0.0)
            fragTexCoord.y = 1.0 - inTexCoord.y;
        fragTint = ubo.fx.xyz;
        gl_Position = vec4(inPosition.x, inPosition.y * sign(ubo.proj[1][1]), 0.9999, 1.0);
        return;
    }

    vec3 world;
    mat3 rotation;
    if (ubo.fx.w == 0.0) {
        // Keep the OBJ pivot. The sample scales the mesh at load time by 0.35.
        float time = ubo.fx.x;
        mat3 spin = yaw(time * 0.75) * pitch(sin(time * 0.6) * 0.08);
        world = spin * (inPosition * (0.35 * 0.228)) + vec3(0, -0.34, 0);
        fragNormal = normalize(spin * inNormal);
        fragTint = vec3(1);
        rotation = pitch(radians(-10.0));
    } else {
        const vec3 tints[8] = vec3[8](
            vec3(0.65,0.95,1), vec3(0.45,0.56,1), vec3(1,0.63,0.25), vec3(1,0.92,0.35),
            vec3(0.48,1,0.45), vec3(0.82,0.48,1), vec3(1,0.42,0.42), vec3(0.55,0.58,0.62));
        fragTint = tints[int(ubo.fx.w) - 1];
        world = (ubo.model * vec4(inPosition, 1)).xyz;
        fragNormal = normalize(inNormal);
        float c = cos(ubo.fx.z), s = sin(ubo.fx.z);
        rotation = pitch(ubo.fx.x) * yaw(ubo.fx.y) * mat3(c,s,0, -s,c,0, 0,0,1);
    }
    fragWorldPos = world;
    gl_Position = ubo.proj * ubo.view * vec4(rotation * world, 1.0);
}
