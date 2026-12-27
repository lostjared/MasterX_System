#version 450

layout(location = 0) in vec2 texCoord;
layout(location = 1) in vec3 surfaceNormal;
layout(location = 2) in vec3 tint;
layout(location = 3) in vec3 viewPosition;
layout(location = 4) in vec3 barycentric;
layout(location = 5) flat in int wireframe;
layout(location = 0) out vec4 color;
layout(binding = 0) uniform sampler2D texSampler;

void main() {
    if (wireframe != 0) {
        vec3 edge = smoothstep(vec3(0.0), max(fwidth(barycentric), vec3(0.0001)), barycentric);
        if (min(min(edge.x, edge.y), edge.z) > 0.8) discard;
    }

    vec3 normal = normalize(surfaceNormal);
    vec3 light = normalize(vec3(0.1, 0.35, 1.0));
    vec3 base = wireframe != 0 ? tint :
        texture(texSampler, texCoord).rgb * mix(vec3(1.0), tint, 0.3);
    vec3 halfAngle = normalize(light - normalize(viewPosition));
    color = vec4(base * (0.5 + max(dot(normal, light), 0.0) * 0.7) +
                 vec3(0.28) * pow(max(dot(normal, halfAngle), 0.0), 48.0), 1.0);
}
