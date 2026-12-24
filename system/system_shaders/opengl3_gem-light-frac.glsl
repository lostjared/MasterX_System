#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

// Helper for smoother gl_FragColor cycling
vec3 palette(float t) {
    vec3 a = vec3(0.5, 0.5, 0.5);
    vec3 b = vec3(0.5, 0.5, 0.5);
    vec3 c = vec3(1.0, 1.0, 1.0);
    vec3 d = vec3(0.263, 0.416, 0.557);
    return a + b * cos(6.28318 * (c * t + d));
}

void main(void) {
    // 1. Setup coordinates (centered and aspect-corrected)
    vec2 uv = (vUV * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);
    vec2 uv0 = uv; // Store original UVs for global glow
    vec3 finalColor = vec3(0.0);

    // 2. The Fractal Loop
    // This is where the magic happens. We iterate to create layers.
    for (float i = 0.0; i < 4.0; i++) {
        
        // FRACTAL FOLDING: 
        // This 'fract' creates the repetition. The '-0.5' re-centers each "tile".
        uv = fract(uv * 1.5) - 0.5;

        // Calculate distance from center of the current fold
        float d = length(uv) * exp(-length(uv0));

        // Create a pulsing spectral gl_FragColor based on depth (i) and time
        vec3 col = palette(length(uv0) + i * 0.4 + uTime * 0.4);

        // This equation creates the "neon" thin lines
        // d starts as distance, sin makes it a wave, abs makes it a sharp line
        d = sin(d * 8.0 + uTime) / 8.0;
        d = abs(d);

        // Intensify the glow (inverse relationship)
        d = pow(0.01 / d, 1.2);

        finalColor += col * d;
    }

    // 3. Texture Integration
    // We distort the texture lookup using the fractal coordinates
    vec2 distortion = uv * 0.1;
    vec4 texColor = texture2D(uTex, vUV + distortion);

    // Mix the fractal neon with the texture
    vec3 composite = mix(texColor.rgb, finalColor, 0.6);
    
    // Add a bit of your original "sin" madness for the finish
    gl_FragColor = vec4(composite, texColor.a);
}