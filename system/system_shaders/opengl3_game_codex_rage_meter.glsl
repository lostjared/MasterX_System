#version 130
// Rage meter: fiery edge buildup and center heat punch.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    float r2 = dot(p, p);
    float edge = smoothstep(0.08, 0.33, r2);
    float flame = sin(atan(p.y, p.x) * 14.0 + uTime * 7.0 + length(p) * 20.0) * 0.5 + 0.5;
    vec2 uv = vUV + normalize(p + 1e-5) * edge * flame * 0.018;
    vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;
    vec3 fire = mix(vec3(0.8, 0.0, 0.0), vec3(1.0, 0.75, 0.05), flame);
    c = mix(c, fire, edge * (0.25 + 0.35 * sin(uTime * 4.0) * 0.5 + 0.35));
    gl_FragColor = vec4(c, 1.0);
}
