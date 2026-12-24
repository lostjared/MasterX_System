#version 130
// Pulsing red boss-fight warning vignette with edge bands.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 v = vUV - 0.5;
    float r = length(v);
    float pulse = 0.5 + 0.5 * sin(uTime * 6.0);
    float vig = smoothstep(0.25, 0.75, r);
    vec3 red = vec3(1.0, 0.05, 0.05);
    c = mix(c, c * 0.6 + red * 0.7, vig * (0.4 + 0.5 * pulse));
    float band = step(0.95, abs(vUV.y - 0.5) * 2.0);
    c = mix(c, red, band * pulse * 0.9);
    gl_FragColor = vec4(c, 1.0);
}
