#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    vec2 normPos = (gl_FragCoord.xy / uResolution.xy) * 2.0 - 1.0;
    float dist = length(normPos);
    float phase = sin(dist * 10.0 - uTime * 4.0);
    vec2 tcAdjusted = vUV + (normPos * 0.305 * phase);
    vec4 color1 = texture2D(uTex, tcAdjusted);
    vec2 centeredCoord = (vUV * 2.0) - vec2(1.0, 1.0);
    float stretchFactor = 1.0 + (1.0 - abs(centeredCoord.y)) * 0.5;
    centeredCoord.x *= sin(stretchFactor * uTime);
    vec2 stretchedCoord = (centeredCoord + vec2(1.0, 1.0)) / 2.0;
    vec4 color2 = texture2D(uTex, stretchedCoord);

    float glitchFactor = sin(uTime * 50.0);
    vec4 glitchColor = texture2D(uTex, vUV + vec2(glitchFactor * 0.1, glitchFactor * 0.1));
    
    gl_FragColor = mix(mix(color1, color2, 0.5), glitchColor, 0.5);
}
