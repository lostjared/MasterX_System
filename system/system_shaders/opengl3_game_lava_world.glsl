#version 130
// Lava-world tint with rising heat distortion at the bottom.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float heatAmt = pow(1.0 - vUV.y, 1.5);
    vec2 uv = vUV;
    uv.x += sin(vUV.y * 30.0 + uTime * 4.0) * 0.006 * heatAmt;
    uv.y += cos(vUV.x * 24.0 + uTime * 3.0) * 0.004 * heatAmt;
    vec3 c = texture2D(uTex, uv).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 lava = mix(vec3(0.18, 0.02, 0.0), vec3(1.4, 0.8, 0.15), pow(lum, 0.8));
    c = mix(c, lava, 0.55);
    c += vec3(0.5, 0.15, 0.0) * heatAmt * 0.18;
    gl_FragColor = vec4(c, 1.0);
}
