#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;


vec2 mirror(vec2 uv) {
    return abs(fract(uv * 0.5 + 0.5) * 2.0 - 1.0);
}

void main(void) {

    vec2 uv = (vUV - 0.5) * 2.0;
    uv.x *= uResolution.x / uResolution.y;
    float iter = 0.0;
    float max_iter = 6.0;
    float time_pulse = sin(uTime * 0.2) * 0.5 + 0.5;

    for (float i = 0.0; i < max_iter; i++) {
        uv = abs(uv) - 0.5;
        
        float angle = uTime * 0.1 + i * 0.5;
        float s = sin(angle), c = cos(angle);
        uv *= mat2(c, -s, s, c);
        
        // Scale space: This creates the "infinite zoom" feel
        uv *= 1.1 + 0.1 * time_pulse;
        iter = i;
    }

    // 3. Texture Sampling with Fractal Distortion
    // We use the final warped UV to sample the texture
    vec2 fractal_tc = mirror(uv);
    vec4 texColor = texture2D(uTex, fractal_tc);

    // 4. Color Logic (Evolved from your colorShift)
    // We use the iteration depth 'iter' to modulate colors
    vec3 fractalCol = 0.5 + 0.5 * cos(vec3(0.0, 2.0, 4.0) + length(uv) + uTime);
    
    // Mix the original texture with the mathematical fractal glow
    vec3 finalRGB = mix(texColor.rgb, fractalCol, 0.4);
    
    // Add a subtle "bloom" effect based on the fractal edges
    float bloom = 0.02 / abs(sin(length(uv) - uTime));
    finalRGB += bloom * fractalCol;

    gl_FragColor = vec4(finalRGB, 1.0);
}