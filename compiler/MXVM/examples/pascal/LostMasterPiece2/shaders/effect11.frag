#version 450
// Adapted from LostMasterPiece2 data/gfx/bubble.glsl
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D textTexture;
#define time_f params.x

void effect() {
    vec2 uv = tc * 2.0 - 1.0;
    float len = length(uv);
    float bubble = smoothstep(0.8, 1.0, 1.0 - len);
    vec2 distort = uv * (1.0 + 0.1 * sin(time_f + len * 20.0));
    vec4 texColor = texture(textTexture, distort * 0.5 + 0.5);
    color = mix(texColor, vec4(1.0, 1.0, 1.0, 1.0), bubble);
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
