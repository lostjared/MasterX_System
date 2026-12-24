#version 130
// 2.39:1 cinema letterbox with mild warm grade for cutscenes.
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
varying vec2 vUV;
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    float aspect = uResolution.x / uResolution.y;
    float bar = (1.0 - (aspect / 2.39)) * 0.5;
    if (vUV.y < bar || vUV.y > 1.0 - bar) {
        gl_FragColor = vec4(0.0, 0.0, 0.0, 1.0);
        return;
    }
    vec3 c = texture2D(uTex, vUV).rgb;
    c = (c - 0.5) * 1.1 + 0.5;
    c *= vec3(1.06, 1.00, 0.93);
    gl_FragColor = vec4(clamp(c, 0.0, 1.0), 1.0);
}
