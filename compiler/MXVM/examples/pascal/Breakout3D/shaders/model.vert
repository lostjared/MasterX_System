#version 450

layout(location = 0) in vec3 inPosition;
layout(location = 1) in vec2 inTexCoord;
layout(location = 2) in vec3 inNormal;

layout(location = 0) out vec2 fragTexCoord;
layout(location = 1) out vec3 fragNormal;
layout(location = 2) out vec3 fragTint;
layout(location = 3) out vec3 fragWorldPos;
layout(location = 4) out vec3 fragViewNormal;
layout(location = 5) out vec3 fragViewPos;

layout(binding = 1) uniform UniformBufferObject {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx; // pitch, yaw, zoom, local width scale (0 for intro, negative for background)
} ubo;

void main() {
    if (ubo.fx.w < 0.0) {
        fragTexCoord = inTexCoord;
        fragTint = vec3(ubo.fx.x, 0.7, 0.0);
        // Behind the perspective intro cube, but still inside the far plane.
        gl_Position = vec4(inPosition.x, inPosition.y * sign(ubo.proj[1][1]), 0.9999, 1.0);
        return;
    }

    mat4 model = ubo.model;
    if (ubo.fx.w > 0.0)
        model[0] *= ubo.fx.w;
    vec4 world = model * vec4(inPosition, 1.0);
    fragTexCoord = inTexCoord;
    fragNormal = normalize(transpose(inverse(mat3(model))) * inNormal);
    fragTint = vec3(1.0);
    fragWorldPos = world.xyz;
    fragViewNormal = fragNormal;
    fragViewPos = world.xyz;

    if (ubo.fx.w == 0.0) {
        gl_Position = ubo.proj * ubo.view * world;
        return;
    }

    float cx = cos(ubo.fx.x), sx = sin(ubo.fx.x);
    float cy = cos(ubo.fx.y), sy = sin(ubo.fx.y);
    mat3 pitch = mat3(1, 0, 0, 0, cx, sx, 0, -sx, cx);
    mat3 yaw = mat3(cy, 0, -sy, 0, 1, 0, sy, 0, cy);
    vec3 board = pitch * yaw * world.xyz;
    // Use the renderer's clip-space Y convention for the orthographic board.
    vec2 screen = board.xy * ubo.fx.z / vec2(5.0, 3.75);
    screen.y *= sign(ubo.proj[1][1]);
    gl_Position = vec4(screen, 0.5 - board.z / 200.0, 1.0);
}
