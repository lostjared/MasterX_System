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
    float r = length(p) + 0.0005;
    float a = atan(p.y, p.x);

    float lane = sin(a * 14.0 + log(r) * 18.0 - uTime * 7.0);
    float counterLane = cos(a * 9.0 - log(r) * 24.0 + uTime * 5.0);
    float twist = 8.0 * (1.0 - smoothstep(0.0, 0.9, r)) + 0.9 / r;
    float qa = a + twist + uTime * 0.8 + lane * 0.14;
    float qr = r + lane * 0.045 + counterLane * 0.025;

    vec2 uv = vec2(fract(qa / TAU * 2.0 + qr * 1.5),
                   fract(-log(r) * 0.42 + a / TAU * 3.0 + uTime * 0.35));
    vec2 flow = normalize(vec2(cos(qa), sin(qa))) / ar;
    vec4 c0 = texture2D(uTex, uv);
    vec4 c1 = texture2D(uTex, fract(uv + flow * (0.018 * lane)));
    vec3 rgb = mix(c0.rgb, c1.bgr, 0.28 + 0.18 * counterLane);
    rgb *= 0.82 + 0.28 * abs(lane);
    gl_FragColor = vec4(rgb, c0.a);
}
