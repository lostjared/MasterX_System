#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

// Normalizes the gl_FragColor palette by reducing the depth per channel
vec3 NormalizePalette(vec3 col, float levels) {
    // Scales 0.0-1.0 to 0.0-levels, rounds it, then scales back
    // This creates discrete gl_FragColor steps without shifting the base hue
    return floor(col * levels + 0.5) / levels;
}

void main(void) {
    // Resolution crunch (NES internal resolution)
    vec2 pixelSize = vec2(256.0, 240.0);
    vec2 coord = floor(vUV * pixelSize) / pixelSize;
    
    vec4 texColor = texture2D(uTex, coord);
    
    // Applying a 4-level or 8-level posterization 
    // This keeps colors "normal" but removes the smooth gradients
    vec3 quantizedColor = NormalizePalette(texColor.rgb, 6.0);
    
    gl_FragColor = vec4(quantizedColor, texColor.a);
}