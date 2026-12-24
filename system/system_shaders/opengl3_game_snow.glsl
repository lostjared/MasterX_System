#version 130
// Snow falling - soft white flakes, light density.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float h21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float total = 0.0;
    for (int layer = 0; layer < 3; ++layer) {
        float scale = 30.0 + float(layer) * 25.0;
        float speed = 0.15 + float(layer) * 0.10;
        vec2 uv = vUV * vec2(uResolution.x / uResolution.y, 1.0) * scale;
        uv.x += sin(uv.y * 0.5 + uTime) * 0.3;
        uv.y += uTime * speed * 10.0;
        vec2 cell = floor(uv);
        vec2 f = fract(uv) - 0.5;
        float r = h21(cell);
        float flake = smoothstep(0.18, 0.0, length(f)) * step(0.96, r);
        total += flake * (1.0 - 0.2 * float(layer));
    }
    c += vec3(total) * 0.55;
    gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
