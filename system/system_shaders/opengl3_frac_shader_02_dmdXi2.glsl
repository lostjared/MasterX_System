#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    vec2 folded = p;
    for (int i = 0; i < 6; ++i) {
        folded = abs(folded) / max(dot(folded, folded), 0.18) - 0.72;
        float a = uTime * 0.08 + float(i) * 0.31;
        folded = mat2(cos(a), -sin(a), sin(a), cos(a)) * folded;
    }
    vec2 uv = fract(folded / vec2(aspect, 1.0) + 0.5);
    vec4 source = texture2D(uTex, uv);
    float diamond = abs(folded.x) + abs(folded.y);
    vec3 glow = 0.55 + 0.45 * cos(vec3(0.0, 2.1, 4.2) + diamond * 5.0 - uTime);
    gl_FragColor = vec4(mix(source.rgb, source.rgb * glow * 1.8, 0.6), source.a);
}
