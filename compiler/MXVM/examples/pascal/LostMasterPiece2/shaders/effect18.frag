#version 450
// Adapted from LostMasterPiece2 data/gfx/cyclone.glsl
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D textTexture;
#define time_f params.x
#define iResolution params.yz

void effect() {
    vec2 normCoord = tc;

    vec2 centeredCoord = normCoord - vec2(0.5, 0.5);
    centeredCoord.x *= iResolution.x / iResolution.y;
    float r = length(centeredCoord);
    float theta = atan(centeredCoord.y, centeredCoord.x);
    float twistAmount = 15.0;
    theta += (1.0 - r) * twistAmount * sin(time_f);
    vec2 twistedCoord = vec2(cos(theta), sin(theta)) * r;

    twistedCoord.x *= iResolution.y / iResolution.x;

    twistedCoord += vec2(0.5, 0.5);
    color = texture(textTexture, twistedCoord);
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
