#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

void main(void) {
    // Center coordinates and scale
    vec2 uv = vUV * 2.0 - 1.0;
    
    // Polar coordinates conversion
    float radius = length(uv);
    float angle = atan(uv.y, uv.x);
    
    // Kaleidoscope parameters
    const int slices = 6;  // Number of mirror slices
    float angleSlice = 2.0 * 3.14159 / float(slices);
    
    // Create rotational symmetry and mirroring
    angle = mod(angle, angleSlice * 2.0);
    angle = abs(angle - angleSlice);
    
    // Add time-based rotation
    angle += uTime * 0.5;
    
    // Dynamic distortion effects
    radius *= 1.0 + 0.1 * sin(uTime * 2.0 + angle * 5.0);
    angle += sin(uTime * 1.5 + radius * 5.0) * 0.3;
    
    // Convert back to Cartesian coordinates
    vec2 distortedUV = vec2(cos(angle), sin(angle)) * radius;
    
    // Create swirling effect
    distortedUV *= 0.5 + 0.3 * sin(uTime + radius * 3.0);
    
    // Mirror and tile pattern
    distortedUV = abs(fract(distortedUV * 1.5) * 2.0 - 1.0);
    
    // Final texture sampling with perspective warp
    vec2 finalUV = (distortedUV + 1.0) * 0.5;
    finalUV = fract(finalUV + vec2(uTime * 0.1, 0.0));
    
    gl_FragColor = texture2D(uTex, finalUV);
    
    // Add gl_FragColor cycling effect (optional)
    gl_FragColor.rgb = mix(gl_FragColor.rgb, fract(gl_FragColor.rgb + uTime * 0.1), 0.2);
}