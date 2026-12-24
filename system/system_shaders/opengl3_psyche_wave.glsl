#version 130
varying vec2 vUV; 
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;
void main(void)
{
    vec2 normCoord = ((gl_FragCoord.xy / uResolution.xy) * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);

    float distanceFromCenter = length(normCoord);
    float wave = sin(distanceFromCenter * 12.0 - uTime * 4.0);

    vec2 tcAdjusted = vUV + (normCoord * 0.301 * wave);

    vec4 textureColor = texture2D(uTex, tcAdjusted);
    gl_FragColor = textureColor;
}
