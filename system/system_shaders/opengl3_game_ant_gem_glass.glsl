#version 130
// Gem glass — frosted glass softening at frame edges only.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    vec2 ts = 1.5 / uResolution;
    vec3 b = (texture2D(uTex, vUV + ts).rgb + texture2D(uTex, vUV - ts).rgb
            + texture2D(uTex, vUV + vec2(ts.x, -ts.y)).rgb
            + texture2D(uTex, vUV + vec2(-ts.x, ts.y)).rgb) * 0.25;
    vec2 p = vUV - 0.5;
    float edge = smoothstep(0.15, 0.55, length(p));
    gl_FragColor = vec4(mix(c, b, edge * 1.0), 1.0);
}
