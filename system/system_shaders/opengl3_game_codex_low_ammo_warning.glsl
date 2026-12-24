#version 130
// Low ammo warning: amber HUD stripes with rhythmic edge pulse.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float pulse = 0.5 + 0.5 * sin(uTime * 5.5);
    float stripe = step(0.55, fract((vUV.x + vUV.y) * 18.0 - uTime * 1.8));
    float frame = max(smoothstep(0.16, 0.0, vUV.x), smoothstep(0.84, 1.0, vUV.x));
    frame = max(frame, max(smoothstep(0.13, 0.0, vUV.y), smoothstep(0.87, 1.0, vUV.y)));
    vec3 amber = vec3(1.0, 0.62, 0.08);
    c = mix(c, amber, frame * stripe * pulse * 0.55);
    gl_FragColor = vec4(c, 1.0);
}
