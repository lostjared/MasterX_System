#version 450
layout(location = 0) in vec3 flame;
layout(location = 0) out vec4 color;

void main() {
    float flicker = 0.82 + 0.18 * sin(flame.z * 26.0 + flame.x * 19.0);
    vec3 heat = mix(vec3(1.0, 0.86, 0.45), vec3(1.0, 0.35, 0.04), flame.x);
    color = vec4(heat, flame.y * (1.0 - smoothstep(0.0, 1.0, flame.x))) * flicker;
}
