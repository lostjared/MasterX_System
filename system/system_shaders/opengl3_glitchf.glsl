#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float random(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898, 78.233))) * 43758.5453);
}

void main() {
    vec2 uv = vUV;

    float glitchStrength = 0.05 + 0.03 * sin(uTime * 3.0);
    float glitchLine = step(0.5 + 0.1 * sin(uTime * 10.0), fract(uv.y * 10.0 + uTime * 5.0));
    float displacement = glitchStrength * (random(uv + uTime) - 0.5);

    vec2 distortedUV = uv;
    distortedUV.x += displacement * glitchLine;

    vec4 texColor = texture2D(uTex, distortedUV);

    vec2 offset = vec2(0.01 * sin(uTime * 15.0), 0.01 * cos(uTime * 10.0));
    vec3 glitchRGB = vec3(
        texture2D(uTex, distortedUV + vec2(offset.x, 0.0)).r,
        texture2D(uTex, distortedUV + vec2(-offset.x, offset.y)).g,
        texture2D(uTex, distortedUV + vec2(0.0, -offset.y)).b
    );

    float strobe = step(0.5, fract(uTime * 10.0)) * 0.2;

    gl_FragColor = vec4(mix(texColor.rgb, glitchRGB, glitchLine + strobe), texColor.a);
}

