#version 450
// Adapted from LostMasterPiece2 data/gfx/elastic.glsl
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D textTexture;
#define time_f params.x

void effect() {
    vec2 center = vec2(0.5, 0.5);

    // Compute vector from center
    vec2 tcFromCenter = tc - center;
    float distance = length(tcFromCenter);
    float angle = atan(tcFromCenter.y, tcFromCenter.x);

    // Spin effect
    float spinSpeed = time_f * 2.0;
    angle += spinSpeed;

    // Elastic stretching and bending effect
    float elasticity = 0.3 + sin(time_f * 2.0) * 0.2;
    float stretch = 1.0 + sin(time_f * 3.0) * 0.3;
    float wave = sin(distance * 10.0 + time_f * 5.0) * elasticity;

    // Apply transformations
    float radius = distance * (stretch + wave);
    vec2 distortedTC = center + vec2(cos(angle), sin(angle)) * radius;

    // Clamp the coordinates to stay within bounds
    distortedTC = clamp(distortedTC, 0.0, 1.0);

    // textTexturele the texture
    color = texture(textTexture, distortedTC);
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
