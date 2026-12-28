#version 450
// Adapted from LostMasterPiece2 data/gfx/breathe.glsl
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
    float scale = 1.0 + 0.1 * sin(time_f * 2.0);
    vec2 scaledCoord = centeredCoord * scale;
    scaledCoord.x *= iResolution.y / iResolution.x;
    scaledCoord += vec2(0.5, 0.5);
    scaledCoord = clamp(scaledCoord, 0.0, 1.0);
    color = texture(textTexture, scaledCoord);
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
