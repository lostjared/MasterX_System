#version 130
// Deep bloom — soft glow on bright pixels (5-tap sample).
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 ts = 1.5 / uResolution;
    vec3 c  = texture2D(uTex, vUV).rgb;
    vec3 b  = texture2D(uTex, vUV + vec2( ts.x, 0.0)).rgb
            + texture2D(uTex, vUV + vec2(-ts.x, 0.0)).rgb
            + texture2D(uTex, vUV + vec2(0.0,  ts.y)).rgb
            + texture2D(uTex, vUV + vec2(0.0, -ts.y)).rgb;
    b *= 0.25;
    vec3 hi = max(b - 0.40, 0.0);
    vec3 outc = c + hi * 1.30;
    gl_FragColor = vec4(outc, 1.0);
}
