#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

const float TAU = 6.28318530718;

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 ar = vec2(aspect, 1.0);
    vec2 p = (vUV - 0.5) * ar;
    float r = length(p) + 0.001;
    float a = atan(p.y, p.x) + uTime * 1.8 + 0.8 / r;
    float bladeCount = 18.0;
    float blade = fract(a / TAU * bladeCount + r * 7.0);
    float edge = smoothstep(0.02, 0.22, blade) * (1.0 - smoothstep(0.68, 0.98, blade));
    float bend = sin(blade * TAU + r * 65.0 - uTime * 15.0);
    float qa = a + (blade - 0.5) * 0.5 + bend * 0.08;
    float qr = r + bend * 0.045;
    vec2 uv = fract(vec2(cos(qa), sin(qa)) * qr / ar + 0.5);
    vec4 c0 = texture2D(uTex, uv);
    vec4 c1 = texture2D(uTex, fract(uv.yx + vec2(blade, r) * 0.15));
    vec3 rgb = mix(c0.rgb, c1.bgr, (1.0 - edge) * 0.5);
    rgb *= 0.48 + edge * 0.9;
    gl_FragColor = vec4(rgb, c0.a);
}
