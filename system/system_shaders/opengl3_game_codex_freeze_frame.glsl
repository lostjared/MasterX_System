#version 130
// Freeze frame: icy desaturation, frost veins, and cold vignette.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec2 p = vUV - 0.5;
    float vein = pow(abs(sin((p.x + p.y) * 45.0 + sin(p.x * 20.0) * 3.0)), 18.0);
    float edge = smoothstep(0.08, 0.42, dot(p, p));
    vec3 ice = mix(vec3(lum), vec3(0.55, 0.85, 1.0), 0.45);
    c = mix(c, ice, 0.65);
    c += vec3(0.5, 0.85, 1.0) * (vein * 0.35 + edge * 0.25);
    gl_FragColor = vec4(c, 1.0);
}
