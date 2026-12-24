#version 130
// Portal rift: twisting center tear with cyan-magenta energy.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

mat2 rot(float a) {
    float s = sin(a), c = cos(a);
    return mat2(c, -s, s, c);
}

void main(void) {
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / max(uResolution.y, 1.0);
    float r = length(p);
    float twist = (0.6 - r) * 4.0 * smoothstep(0.55, 0.0, r);
    vec2 q = rot(twist + uTime * 0.8) * p;
    vec2 uv = q / max(0.35 + r, 0.1) + 0.5;
    vec3 c = texture2D(uTex, clamp(uv, 0.0, 1.0)).rgb;
    float rim = smoothstep(0.035, 0.0, abs(r - 0.28));
    vec3 energy = 0.55 + 0.45 * cos(vec3(0.0, 2.2, 4.1) + atan(p.y, p.x) * 3.0 + uTime * 4.0);
    c += energy * rim * 1.2;
    gl_FragColor = vec4(c, 1.0);
}
