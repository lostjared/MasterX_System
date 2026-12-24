#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float random(vec2 st) {
    return fract(sin(dot(st.xy, vec2(12.9898, 78.233))) * 43758.5453123);
}

vec3 pencilSketch(sampler2D tex, vec2 uv) {
    float edgeThreshold = 0.3;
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
    float noise = random(uv * uTime) * 0.1;
    float sketch = (edge > edgeThreshold) ? 0.0 : 1.0;
    sketch += noise;

    vec3 gl_FragColor = vec3(sketch);

    return gl_FragColor;
}

void main(void) {
    vec3 sketchColor = pencilSketch(uTex, vUV);
    gl_FragColor = vec4(sketchColor, 1.0);
}
