#version 130
// Target lock: animated reticle, range rings, and subtle contrast lift.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / max(uResolution.y, 1.0);
    float r = length(p);
    float a = atan(p.y, p.x);
    float ring = smoothstep(0.006, 0.0, abs(r - 0.23)) + smoothstep(0.006, 0.0, abs(r - 0.37));
    float ticks = step(0.96, sin(a * 32.0 + uTime * 2.0) * 0.5 + 0.5) * smoothstep(0.42, 0.18, r);
    float cross = smoothstep(0.004, 0.0, abs(p.x)) * smoothstep(0.42, 0.08, abs(p.y));
    cross += smoothstep(0.004, 0.0, abs(p.y)) * smoothstep(0.42, 0.08, abs(p.x));
    vec3 c = texture2D(uTex, vUV).rgb;
    c = (c - 0.5) * 1.08 + 0.5 + vec3(1.0, 0.12, 0.05) * min(1.0, ring + ticks + cross) * 0.8;
    gl_FragColor = vec4(c, 1.0);
}
