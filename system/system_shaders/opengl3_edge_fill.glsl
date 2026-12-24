#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

vec3 edgeDetection(sampler2D tex, vec2 uv) {
    vec2 offset = vec2(1.0 / uResolution.x, 1.0 / uResolution.y);

    float gx =
          -1.0 * texture2D(tex, uv + vec2(-offset.x, -offset.y)).r
        + -2.0 * texture2D(tex, uv + vec2(-offset.x, 0.0)).r
        + -1.0 * texture2D(tex, uv + vec2(-offset.x, offset.y)).r
        +  1.0 * texture2D(tex, uv + vec2(offset.x, -offset.y)).r
        +  2.0 * texture2D(tex, uv + vec2(offset.x, 0.0)).r
        +  1.0 * texture2D(tex, uv + vec2(offset.x, offset.y)).r;

    float gy =
          -1.0 * texture2D(tex, uv + vec2(-offset.x, -offset.y)).r
        + -2.0 * texture2D(tex, uv + vec2(0.0, -offset.y)).r
        + -1.0 * texture2D(tex, uv + vec2(offset.x, -offset.y)).r
        +  1.0 * texture2D(tex, uv + vec2(-offset.x, offset.y)).r
        +  2.0 * texture2D(tex, uv + vec2(0.0, offset.y)).r
        +  1.0 * texture2D(tex, uv + vec2(offset.x, offset.y)).r;

    float edge = sqrt(gx * gx + gy * gy);
    float threshold = 0.3;
    vec3 edgeColor = (edge > threshold) ? vec3(1.0) : vec3(0.0);

    return edgeColor;
}

vec3 rainbowBackground(vec2 uv, float uTime) {
    float hue = mod(uTime + length(uv), 1.0);
    float r = abs(hue * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(hue * 6.0 - 2.0);
    float b = 2.0 - abs(hue * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

void main(void) {
    vec3 edgeColor = edgeDetection(uTex, vUV);
    vec3 bgColor = rainbowBackground(vUV, uTime);
    vec3 finalColor = mix(bgColor, vec3(1.0), step(0.5, edgeColor.r));
    gl_FragColor = vec4(finalColor, 1.0);
}
