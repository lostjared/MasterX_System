#version 130
// Drifting bright dust specks layered over the image. Adds atmosphere.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float hash21(vec2 p) {
    p = fract(p * vec2(123.34, 456.21));
    p += dot(p, p + 45.32);
    return fract(p.x * p.y);
}

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 uv = vUV * vec2(uResolution.x / uResolution.y, 1.0) * 70.0;
    uv.y += uTime * 0.6;
    vec2 cell = floor(uv);
    vec2 f = fract(uv);
    float r = hash21(cell);
    vec2 center = vec2(hash21(cell + 17.0), hash21(cell + 43.0));
    float d = length(f - center);
    float spark = smoothstep(0.06, 0.0, d) * step(0.985, r);
    c += vec3(spark) * 0.55;
    gl_FragColor = vec4(c, 1.0);
}
