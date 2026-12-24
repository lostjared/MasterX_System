#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
void main() {
    vec2 uv = gl_FragCoord.xy / uResolution;
    vec4 texColor = texture2D(uTex, uv);
    float distortion = sin(uv.x * 50.0 + uTime * 2.0) * cos(uv.y * 50.0 - uTime * 2.0);
    float xor_effect_r = mod((texColor.r * 255.0) + distortion * 255.0, 256.0) / 255.0;
    float xor_effect_g = mod((texColor.g * 255.0) + distortion * 255.0, 256.0) / 255.0;
    float xor_effect_b = mod((texColor.b * 255.0) + distortion * 255.0, 256.0) / 255.0;
    vec3 rainbow = vec3(
        0.5 + 0.5 * sin(uTime + uv.x * 10.0),
        0.5 + 0.5 * sin(uTime + uv.y * 10.0 + 2.0),
        0.5 + 0.5 * sin(uTime + (uv.x + uv.y) * 10.0 + 4.0)
    );
    vec3 finalColor = mix(vec3(xor_effect_r, xor_effect_g, xor_effect_b), rainbow, 0.5);
    gl_FragColor = vec4(finalColor, texColor.a);
}
