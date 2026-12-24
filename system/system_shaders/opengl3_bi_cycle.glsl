#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    vec2 uv = vUV * 2.0 - 1.0;
    float angle = atan(uv.y, uv.x);
    float radius = length(uv);

    int numSpokes = 32;
    float spokeWidth = 0.05;
    float spokeAngle = radians(360.0 / float(numSpokes));
    float spokePattern = mod(angle + uTime * 2.0, spokeAngle) - spokeAngle / 2.0;
    float spoke = smoothstep(-spokeWidth, 0.0, spokePattern) - smoothstep(0.0, spokeWidth, spokePattern);
    float centerGlow = exp(-radius * 20.0);
    vec4 texColor = texture2D(uTex, uv * 0.5 + 0.5);
    float glow = max(spoke, centerGlow);
    
    gl_FragColor = texColor * vec4(glow, glow, glow, 1.0);
}
