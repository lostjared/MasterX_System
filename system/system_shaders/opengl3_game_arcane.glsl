#version 130
// Magic / arcane purple aura grade.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float lum = dot(c, vec3(0.299, 0.587, 0.114));
    vec3 arcane = mix(c, vec3(lum) * vec3(0.65, 0.35, 1.00), 0.40);
    vec2 v = vUV - 0.5;
    float halo = smoothstep(0.55, 0.10, dot(v, v));
    arcane += vec3(0.18, 0.06, 0.30) * halo * 0.35;
    gl_FragColor = vec4(clamp(arcane, 0.0, 1.0), 1.0);
}
