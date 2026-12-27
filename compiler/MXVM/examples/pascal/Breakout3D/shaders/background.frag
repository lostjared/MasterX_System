#version 450

layout(location = 0) in vec2 fragTexCoord;
layout(location = 2) in vec3 fragTint;
layout(location = 0) out vec4 out_color;

layout(binding = 0) uniform sampler2D sprite_tex;

void main() {
    float time_f = fragTint.x;
    float brightness = fragTint.y;
    vec2 uv = fragTexCoord * 2.0 - 1.0;
    float len = length(uv);
    float bubble = smoothstep(0.8, 1.0, 1.0 - len);
    vec2 distort = uv * (1.0 + 0.1 * sin(time_f + len * 20.0));
    vec4 texColor = texture(sprite_tex, distort * 0.5 + 0.5);
    out_color = vec4(mix(texColor.rgb, vec3(1.0), bubble) * brightness, 1.0);
}
