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
    vec3 edgeColor = vec3(0.0);

    if (edge > threshold) {
        float hue = mod(uTime + length(uv), 1.0);
        float r = abs(hue * 6.0 - 3.0) - 1.0;
        float g = 2.0 - abs(hue * 6.0 - 2.0);
        float b = 2.0 - abs(hue * 6.0 - 4.0);
        edgeColor = clamp(vec3(r, g, b), 0.0, 1.0);
    }

    return edgeColor;
}

void main(void) {
    vec3 edgeColor = edgeDetection(uTex, vUV);
    gl_FragColor = vec4(edgeColor, 1.0);
}
