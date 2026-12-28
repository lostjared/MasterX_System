#version 450
// Adapted from LostMasterPiece2 data/gfx/fisheye.glsl
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D textTexture;
#define time_f params.x

void effect() {
    vec2 center = vec2(0.5, 0.5);
    float strength = 0.5 + sin(time_f) * 0.5 * 8.0;
    vec2 tcFromCenter = tc - center;
    float distance = length(tcFromCenter);
    float angle = atan(tcFromCenter.y, tcFromCenter.x);
    float radius = distance * (1.0 + strength * (distance * distance));
    vec2 distortedTC = center + vec2(cos(angle), sin(angle)) * radius;
    distortedTC = clamp(distortedTC, 0.0, 1.0);
    color = texture(textTexture, distortedTC);
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
