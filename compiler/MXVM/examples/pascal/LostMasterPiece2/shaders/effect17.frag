#version 450
// Adapted from LostMasterPiece2 data/gfx/crystalball.glsl
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D textTexture;
#define time_f params.x
#define iResolution params.yz

void effect() {
    float aspectRatio = iResolution.x / iResolution.y;
    vec2 correctedCenter = vec2(0.5, 0.5 / aspectRatio);
    vec2 adjustedTC = tc;
    adjustedTC.y /= aspectRatio;
    vec2 toCenter = adjustedTC - correctedCenter;
    float dist = length(toCenter) * aspectRatio;
    float zoomRange = 0.1 + (0.5 + 0.5 * sin(time_f * 2.0)) * 6.0;
    float dynamicRadius = 0.2 * zoomRange;
    if (dist < dynamicRadius) {
        float refractStrength = 0.5 * zoomRange;
        vec2 refractTC = toCenter * (1.0 - refractStrength * sqrt(1.0 - (dist / dynamicRadius))) / dist;
        refractTC.y *= aspectRatio;
        color = texture(textTexture, correctedCenter + refractTC);
    } else {
        color = texture(textTexture, adjustedTC);
    }
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
