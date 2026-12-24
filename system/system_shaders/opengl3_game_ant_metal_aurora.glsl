#version 130
// Metal aurora — green/violet aurora ribbons drifting overhead, edge-faded.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec3 c = texture2D(uTex, vUV).rgb;
    float band = sin(vUV.x * 6.0 + uTime * 0.5 + sin(vUV.y * 3.0 + uTime * 0.2) * 1.5);
    band = band * 0.5 + 0.5;
    float top = smoothstep(0.7, 0.0, vUV.y);
    vec3 a = mix(vec3(0.10, 0.95, 0.50), vec3(0.65, 0.30, 1.10), band);
    gl_FragColor = vec4(c + a * top * 0.55, 1.0);
}
