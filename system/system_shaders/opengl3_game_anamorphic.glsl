#version 130
// Lens flare anamorphic streak when bright pixels are present.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 px = 1.0 / uResolution;
    vec3 c = texture2D(uTex, vUV).rgb;
    vec3 streak = vec3(0.0);
    float total = 0.0;
    for (int i = -8; i <= 8; ++i) {
        vec3 s = texture2D(uTex, vUV + vec2(float(i) * px.x * 3.0, 0.0)).rgb;
        float bright = max(0.0, max(s.r, max(s.g, s.b)) - 0.75);
        float w = exp(-float(i*i) * 0.05);
        streak += s * bright * w;
        total += w;
    }
    streak /= max(total, 0.001);
    streak *= vec3(0.5, 0.7, 1.0);
    gl_FragColor = vec4(c + streak * 0.7, 1.0);
}
