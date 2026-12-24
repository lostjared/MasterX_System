#version 130
// Lava damage: molten heat shimmer and orange overexposure.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 p = vUV - 0.5;
    float heat = sin(vUV.y * 80.0 + uTime * 9.0) * 0.006;
    heat += sin(vUV.x * 35.0 - uTime * 4.0) * 0.004;
    vec3 c = texture2D(uTex, clamp(vUV + vec2(heat, heat * 0.4), 0.0, 1.0)).rgb;
    float edge = smoothstep(0.08, 0.35, dot(p, p));
    float pulse = 0.55 + 0.45 * sin(uTime * 3.0);
    vec3 lava = vec3(1.0, 0.32, 0.02);
    c = mix(c, lava + c * 0.35, edge * pulse * 0.55);
    gl_FragColor = vec4(c, 1.0);
}
