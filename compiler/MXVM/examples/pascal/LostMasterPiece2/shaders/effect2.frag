#version 450
// Adapted from LostMasterPiece2 data/gfx/analog.glsl
layout(location=0) in vec2 tc;
layout(location=1) in vec4 params;
layout(location=0) out vec4 color;
layout(binding=0) uniform sampler2D textTexture;
#define time_f params.x
#define iResolution params.yz

vec3 analogEffect(vec2 uv) {
    vec3 col = texture(textTexture, uv).rgb;

    float offset = 0.002;
    col.r = texture(textTexture, uv + vec2(offset, 0.0)).r;
    col.b = texture(textTexture, uv - vec2(offset, 0.0)).b;

    float noise = fract(sin(dot(uv.xy + time_f, vec2(12.9898, 78.233))) * 43758.5453);
    col += noise * 0.05;

    float scanline = sin(uv.y * iResolution.y * 3.0 + time_f * 20.0) * 0.05;
    col -= vec3(scanline);

    float vignette = 1.0 - smoothstep(0.8, 1.0, length(uv - 0.5) * 1.5);
    col *= vignette;

    return col;
}

void effect() {
    vec2 uv = tc;
    vec3 col = analogEffect(uv);
    color = vec4(col, 1.0);
}

void main() {
    effect();
    color = vec4(clamp(color.rgb, 0.0, 1.0) * params.w, 1.0);
}
