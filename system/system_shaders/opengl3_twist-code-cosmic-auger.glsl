#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

const float TAU = 6.28318530718;

vec2 mirrorRepeat(vec2 p) {
    return 1.0 - abs(mod(p, 2.0) - 1.0);
}

vec2 auger(vec2 uv, float phase) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 p = (uv - 0.5) * ar;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x);
    float teeth = sin(a * 20.0 - log(r) * 31.0 - uTime * 13.0 + phase);
    float bore = 1.45 / r + uTime * 1.35 + teeth * 0.32;
    a += bore;
    r += teeth * 0.052 + sin(r * 88.0 - uTime * 17.0) * 0.026;
    return mirrorRepeat(vec2(cos(a), sin(a)) * r / ar + 0.5);
}

void main(void) {
    vec2 u0 = auger(vUV, 0.0);
    vec2 u1 = auger(vUV, 0.21);
    vec2 u2 = auger(vUV, -0.21);
    vec3 drilled = vec3(texture2D(uTex, u1).r,
                        texture2D(uTex, u0).g,
                        texture2D(uTex, u2).b);
    float r = length(vUV - 0.5) + 0.001;
    float ring = pow(0.5 + 0.5 * sin(-log(r) * 28.0 - uTime * 15.0), 3.0);
    vec3 echo = texture2D(uTex, mirrorRepeat(vec2(atan(vUV.y - 0.5, vUV.x - 0.5) / TAU * 4.0,
                                                       -log(r) + uTime))).bgr;
    vec3 rgb = mix(drilled, echo, 0.18 + ring * 0.32);
    rgb *= 0.62 + ring * 0.85;
    gl_FragColor = vec4(rgb, texture2D(uTex, u0).a);
}
