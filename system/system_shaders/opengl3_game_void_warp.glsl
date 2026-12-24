#version 130
// Black-hole gravitational lens warp at the screen center.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 v = vUV - 0.5;
    float r = length(v);
    float pull = 0.06 / (r * r + 0.04);
    vec2 dir = normalize(v + 1e-5);
    vec2 uv = vUV - dir * pull * 0.02;
    vec3 c = texture2D(uTex, uv).rgb;
    float core = smoothstep(0.10, 0.0, r);
    c = mix(c, vec3(0.0), core);
    float ringR = 0.18 + 0.01 * sin(uTime * 1.5);
    float ring = exp(-pow((r - ringR) * 30.0, 2.0));
    c += vec3(0.4, 0.2, 0.7) * ring;
    gl_FragColor = vec4(c, 1.0);
}
