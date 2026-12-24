#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 p = (vUV - 0.5) * ar;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float phaseA = sin(r * 47.0 - a * 8.0 - uTime * 10.0);
    float phaseB = cos(r * 53.0 + a * 11.0 + uTime * 7.0);
    float interference = phaseA * phaseB;
    a += uTime + 1.2 / r + interference * 0.55;
    r += (phaseA + phaseB) * 0.035;
    vec2 uvA = fract(vec2(cos(a), sin(a)) * r / ar + 0.5);
    vec2 uvB = fract(vec2(cos(-a + phaseB), sin(-a + phaseB)) * (r + 0.04) / ar + 0.5);
    vec4 c0 = texture2D(uTex, uvA);
    vec4 c1 = texture2D(uTex, uvB);
    float gate = smoothstep(-0.25, 0.25, interference);
    vec3 rgb = mix(c0.rgb, c1.bgr, gate * 0.62);
    rgb *= 0.8 + abs(interference) * 0.55;
    gl_FragColor = vec4(rgb, c0.a);
}
