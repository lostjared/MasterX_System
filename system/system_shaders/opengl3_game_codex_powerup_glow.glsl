#version 130
// Powerup glow: bright radial bloom with rotating gl_FragColor cycle.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    vec3 c = texture2D(uTex, vUV).rgb;
    float glow = pow(max(0.0, 1.0 - length(p) * 1.8), 2.0);
    vec3 tint = 0.55 + 0.45 * cos(vec3(0.0, 2.1, 4.2) + uTime * 2.0);
    vec2 px = 1.0 / max(uResolution, vec2(1.0));
    vec3 bloom = texture2D(uTex, vUV + vec2(px.x * 3.0, 0)).rgb + texture2D(uTex, vUV - vec2(px.x * 3.0, 0)).rgb;
    bloom += texture2D(uTex, vUV + vec2(0, px.y * 3.0)).rgb + texture2D(uTex, vUV - vec2(0, px.y * 3.0)).rgb;
    c = c * 0.8 + bloom * 0.08 + tint * glow * 0.45;
    gl_FragColor = vec4(c, 1.0);
}
