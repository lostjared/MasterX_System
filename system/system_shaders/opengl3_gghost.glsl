#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
void main() {
    vec2 uv = gl_FragCoord.xy / uResolution;
    vec4 texColor = texture2D(uTex, uv);
    float trail = sin(uTime * 2.0 + length(uv - 0.5)) * 0.5 + 0.5;
    vec3 ghostColor = texColor.rgb * vec3(0.8, 0.9, 1.0) * trail;
    vec3 shiftedColor = vec3(
        texture2D(uTex, uv + vec2(0.01, 0.02) * sin(uTime)).r,
        texture2D(uTex, uv + vec2(-0.02, 0.01) * cos(uTime)).g,
        texture2D(uTex, uv + vec2(0.02, -0.01) * sin(uTime)).b
    );
    vec3 finalColor = mix(ghostColor, shiftedColor, 0.5);
    gl_FragColor = vec4(finalColor, texColor.a);
}

