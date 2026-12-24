#version 130
// Metal orbital — subtle ring highlight around screen center, slow rotation.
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
    float a = atan(p.y, p.x) + uTime * 0.4;
    float ring = smoothstep(0.05, 0.0, abs(r - 0.32));
    float arc = smoothstep(0.0, 0.5, sin(a * 2.0)) * ring;
    gl_FragColor = vec4(c + vec3(0.85, 0.95, 1.15) * arc * 0.65, 1.0);
}
