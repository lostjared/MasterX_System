#version 130
// Metal vortex — soft swirling tint near center, no positional warp.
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
    float swirl = 0.5 + 0.5 * sin(a * 4.0 - r * 12.0 + uTime * 1.0);
    float mask = smoothstep(0.55, 0.0, r);
    vec3 tint = mix(vec3(0.45, 0.30, 0.95), vec3(0.95, 0.30, 0.60), swirl);
    gl_FragColor = vec4(c + tint * mask * 0.45, 1.0);
}
