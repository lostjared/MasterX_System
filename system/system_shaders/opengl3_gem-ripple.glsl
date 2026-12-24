#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

// Helper for seamless coordinate wrapping
vec2 mirror(vec2 uv) {
    vec2 m = mod(uv, 2.0);
    return mix(m, 2.0 - m, step(1.0, m));
}

// Better random vector generation
vec2 hash2(float n) {
    return fract(sin(vec2(n, n + 1.0)) * vec4(43758.5453, 12345.6789, 22578.1459, 98765.4321).xy);
}

void main(void) {
    // 1. Smooth Path Generation
    float t = uTime * 0.5;
    float t_floor = floor(t);
    float t_fract = smoothstep(0.0, 1.0, fract(t)); // Smooth transition
    
    vec2 p0 = hash2(t_floor);
    vec2 p1 = hash2(t_floor + 1.0);
    vec2 center = mix(p0, p1, t_fract);

    // 2. Space Distortion
    vec2 uv = vUV - center;
    float r = length(uv);
    float angle = atan(uv.y, uv.x);

    // Dynamic Swirl that breathes
    float swirl = sin(uTime * 0.4) * 3.0;
    angle += swirl * exp(-r * 2.0); // Swirl is strongest at the center

    // Reconstruct UVs
    vec2 warpedUV = center + vec2(cos(angle), sin(angle)) * r;
    
    // Add a gentle "liquid" wave
    warpedUV += 0.015 * vec2(sin(vUV.y * 10.0 + uTime), cos(vUV.x * 10.0 + uTime));

    // 3. Chromatic Aberration (The "Neat" Factor)
    // We sample the texture 3 times at slightly different offsets
    float shift = 0.005 * r; 
    float r_chan = texture2D(uTex, mirror(warpedUV + shift)).r;
    float g_chan = texture2D(uTex, mirror(warpedUV)).g;
    float b_chan = texture2D(uTex, mirror(warpedUV - shift)).b;

    // 4. Final Polish
    vec3 finalCol = vec3(r_chan, g_chan, b_chan);
    
    // Add a subtle vignette to focus on the center distortion
    float vignette = smoothstep(1.2, 0.2, r);
    finalCol *= vignette;

    gl_FragColor = vec4(finalCol, 1.0);
}