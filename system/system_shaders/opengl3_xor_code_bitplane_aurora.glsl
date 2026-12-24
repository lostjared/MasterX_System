#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

uvec3 bytes(vec3 c) {
    return uvec3(clamp(floor(c * 255.0 + 0.5), 0.0, 255.0));
}

vec3 fromBytes(uvec3 v) {
    return vec3(v & uvec3(255u)) / 255.0;
}

vec3 palette(float t) {
    return 0.5 + 0.5 * cos(6.2831853 * (t + vec3(0.08, 0.38, 0.72)));
}

void main(void) {
    float aspect = max(uResolution.x, 1.0) / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    float curtain = sin(p.x * 8.0 + uTime * 0.8 + sin(p.y * 4.0 - uTime) * 2.0);
    curtain += 0.5 * sin(p.x * 19.0 - uTime * 1.7 + p.y * 7.0);
    vec2 uv = vUV + vec2(curtain * 0.012, sin(p.x * 5.0 + uTime) * 0.009);

    vec3 source = texture2D(uTex, uv).rgb;
    uvec3 src = bytes(source);
    uint plane = uint(clamp(floor((curtain * 0.5 + 0.5) * 7.0), 0.0, 7.0));
    uint movingBit = 1u << plane;
    uvec3 spatial = uvec3(uint(vUV.x * 255.0), uint(vUV.y * 255.0),
                          uint(fract(vUV.x + vUV.y + uTime * 0.05) * 255.0));
    uvec3 manipulated = (src ^ spatial ^ uvec3(movingBit, movingBit << 1u, movingBit << 2u));
    vec3 bitColor = fromBytes(manipulated);

    vec3 aurora = palette(curtain * 0.18 + p.y * 0.22 + uTime * 0.025);
    float veil = smoothstep(-0.7, 0.8, curtain);
    vec3 result = mix(source, bitColor, 0.35 + 0.35 * veil);
    result = mix(result, result * aurora * 1.35, 0.28 + 0.25 * abs(curtain));
    result += aurora * pow(max(curtain, 0.0), 6.0) * 0.3;
    gl_FragColor = vec4(clamp(result, 0.0, 1.0), texture2D(uTex, uv).a);
}
