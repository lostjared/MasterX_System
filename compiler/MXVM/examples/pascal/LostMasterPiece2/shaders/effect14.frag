#version 450
// Adapted from LostMasterPiece2 data/gfx/code_wave.glsl
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D textTexture;
#define time_f params.x

void effect() {
    float yPos = tc.y;
    float wavePhase = sin(yPos * 10.0 + time_f * 2.0);
    vec2 tcAdjusted = tc + vec2(0, wavePhase * 0.305);
    color = texture(textTexture, tcAdjusted);
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
