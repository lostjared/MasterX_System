#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
void main() {
    vec2 uv = gl_FragCoord.xy / uResolution;
    vec4 texColor = texture2D(uTex, uv);
    float xor_effect_r = mod((texColor.r * 255.0) + sin(uv.x * 20.0 + uTime) * 255.0, 256.0) / 255.0;
    float xor_effect_g = mod((texColor.g * 255.0) + cos(uv.y * 20.0 - uTime) * 255.0, 256.0) / 255.0;
    float xor_effect_b = mod((texColor.b * 255.0) + sin((uv.x + uv.y) * 20.0 + uTime) * 255.0, 256.0) / 255.0;
    vec3 finalColor = mix(texColor.rgb, vec3(xor_effect_r, xor_effect_g, xor_effect_b), 0.5);
    gl_FragColor = vec4(finalColor, texColor.a);
}

