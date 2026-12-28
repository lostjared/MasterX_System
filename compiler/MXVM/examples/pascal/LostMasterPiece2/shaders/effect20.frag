#version 450
// Adapted from LostMasterPiece2 data/gfx/deform.glsl
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D textTexture;
#define time_f params.x

void effect() {
    vec2 normCoord = tc;
    float warpAmount = sin(time_f);
    vec2 warp = vec2(
        sin(normCoord.y * 10.0 + time_f) * warpAmount,
        cos(normCoord.x * 10.0 + time_f) * warpAmount
    );
    vec2 warpedCoord = normCoord + warp;
    color = texture(textTexture, warpedCoord);
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
