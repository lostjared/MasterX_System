#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

// A simple pseudo-random noise function based on texture coordinates
float rand(vec2 co) {
    return fract(sin(dot(co, vec2(12.9898,78.233))) * 43758.5453);
}

void main(void) {
    // Determine pixel size in texture coordinates
    vec2 pixelSize = vec2(1.0) / uResolution;

    // Simulate chroma separation: offset the red and blue channels slightly.
    // The horizontal displacement is modulated by a sine wave (which gives a time-varying "wobble")
    float displacement = sin(uTime + vUV.y * 50.0) * 0.5 * pixelSize.x;
    vec2 offset = vec2(displacement, 0.0);
    
    // Sample the texture for each channel:
    // - Red channel: sample shifted slightly to the right (or left depending on sine)
    // - Green channel: sample normally for stability
    // - Blue channel: sample shifted in the opposite direction
    float r = texture2D(uTex, vUV + offset).r;
    float g = texture2D(uTex, vUV).g;
    float b = texture2D(uTex, vUV - offset).b;
    vec3 col = vec3(r, g, b);
    
    // Add a scanline effect by modulating brightness along the vertical axis.
    // The effect multiplies the gl_FragColor by a sinusoid that darkens alternate horizontal lines.
    float scanline = 0.85 + 0.15 * sin(vUV.y * uResolution.y * 3.14159);
    col *= scanline;
    
    // Add some subtle noise to simulate analog signal imperfections.
    float noise = (rand(vUV * uResolution + uTime) - 0.5) * 0.1;
    col += noise;
    
    // Output the final gl_FragColor with full opacity.
    gl_FragColor = vec4(col, 1.0);
}
