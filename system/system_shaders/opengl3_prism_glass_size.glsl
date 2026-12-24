#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

// Spectrum helper for realistic light splitting
vec3 spectrum(float w) {
    vec3 c;
    if (w < 0.2) c = mix(vec3(1,0,1), vec3(0,0,1), w * 5.0);
    else if (w < 0.4) c = mix(vec3(0,0,1), vec3(0,1,0), (w-0.2) * 5.0);
    else if (w < 0.6) c = mix(vec3(0,1,0), vec3(1,1,0), (w-0.4) * 5.0);
    else if (w < 0.8) c = mix(vec3(1,1,0), vec3(1,0,0), (w-0.6) * 5.0);
    else c = vec3(1,0,0);
    return c;
}

// Equilateral triangle SDF scaled for screen space
float sdTriangle(vec2 p, float r) {
    const float k = sqrt(3.0);
    p.x = abs(p.x) - r;
    p.y = p.y + r/k;
    if (p.x + k*p.y > 0.0) p = vec2(p.x - k*p.y, -k*p.x - p.y) / 2.0;
    p.x -= clamp(p.x, -2.0*r, 0.0);
    return -length(p) * sign(p.y);
}

void main(void) {
    vec2 uv = vUV;
    // Normalize coordinates to -1.0 to 1.0, accounting for aspect ratio
    vec2 p = (vUV - 0.5) * 2.0;
    p.x *= uResolution.x / uResolution.y;
    
    // SCALE: 0.9 fills most of the height of the window
    float prismSize = 0.9; 
    
    // EFFECT SETTINGS
    float dispersion = 0.12; // Increased for the larger size
    int samples = 16;        // Increased for smoothness
    
    float d = sdTriangle(p, prismSize);

    if (d < 0.0) {
        vec3 accumulatedColor = vec3(0.0);
        float totalWeight = 0.0;
        
        // Refraction vector: Light "bends" toward the base of the triangle
        vec2 refractDir = normalize(vec2(p.x, p.y + 0.5));

        for (int i = 0; i < samples; i++) {
            float w = float(i) / float(samples - 1);
            float shift = (w - 0.5) * dispersion;
            
            // Apply a slight distortion curve to the refraction
            vec2 sampleUV = uv + (refractDir * shift * (1.0 - abs(d)));
            
            vec3 spec = spectrum(w);
            accumulatedColor += texture2D(uTex, clamp(sampleUV, 0.0, 1.0)).rgb * spec;
            totalWeight += 1.0;
        }
        
        // Normalize and add a slight glass "sheen"
        vec3 finalRGB = accumulatedColor / (float(samples) * 0.45);
        finalRGB += vec3(0.02, 0.03, 0.05); 
        gl_FragColor = vec4(finalRGB, 1.0);
        
    } else {
        gl_FragColor = texture2D(uTex, uv);
        
        // Subtle outer glow/edge definition
        float edge = smoothstep(0.02, 0.0, abs(d));
        gl_FragColor.rgb += edge * 0.3;
    }
}