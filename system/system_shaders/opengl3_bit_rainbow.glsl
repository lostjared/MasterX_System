#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float NESQuantize(float val) {
    return floor(val * 16.0) / 15.0;
}

vec3 NESPalette(vec3 col) {
    col.r = NESQuantize(col.r);
    col.g = NESQuantize(col.g);
    col.b = NESQuantize(col.b);
    return col;
}

vec3 rainbowGradient(float t) {
    float r = 0.5 + 0.5 * cos(6.28318 * t + 0.0);
    float g = 0.5 + 0.5 * cos(6.28318 * t + 2.09439);
    float b = 0.5 + 0.5 * cos(6.28318 * t + 4.18878);
    return vec3(r, g, b);
}

void main(void) {
    vec2 uv = vUV * uResolution.xy / min(uResolution.x, uResolution.y);
    vec2 center = vec2(0.5, 0.5);
    float angle = atan(uv.y - center.y, uv.x - center.x) + uTime;
    float radius = length(uv - center);

    vec3 gradientColor = rainbowGradient(angle / (2.0 * 3.14159));
    gradientColor *= smoothstep(0.4, 0.6, radius);

    vec4 texColor = texture2D(uTex, vUV);
    vec3 blendedColor = mix(texColor.rgb, gradientColor, 0.5);

    vec3 nesColor = NESPalette(blendedColor);

    gl_FragColor = vec4(nesColor, texColor.a);
}
