#version 130
// Glass mandala — circular faceted vignette overlay (geometric, non-distorting).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 p = vUV - 0.5;
    p.x *= uResolution.x / uResolution.y;
    float r = length(p);
    float a = atan(p.y, p.x);
    float seg = 8.0;
    float facet = abs(mod(a, 6.2831 / seg) - 3.1416 / seg);
    float ring = smoothstep(0.10, 0.0, abs(facet - 0.2)) * smoothstep(0.65, 0.20, r);
    gl_FragColor = vec4(c + vec3(0.8, 0.92, 1.15) * ring * 0.55, 1.0);
}
