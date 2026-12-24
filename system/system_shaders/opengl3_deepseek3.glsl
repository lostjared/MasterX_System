#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

vec3 rainbow(float t) {
    return 0.5 + 0.5 * cos(6.28318 * (t + vec3(0.0, 0.333, 0.666)));
}

vec4 waveEffect(vec2 uv, vec4 original) {
    // Horizontal wave parameters
    float hSpeed = 1.5;
    float hFreq = 2.0;
    float hTime = pingPong(uTime * hSpeed, 2.0);
    
    // Vertical wave parameters
    float vSpeed = 1.2;
    float vFreq = 1.5;
    float vTime = pingPong(uTime * vSpeed, 2.0);
    
    // Diagonal wave parameters
    float dSpeed = 2.0;
    float dFreq = 3.0;
    float dTime = pingPong(uTime * dSpeed, 2.0);

    // Create multiple wave patterns
    float wave1 = sin((uv.x * hFreq + hTime) * 6.28318);
    float wave2 = sin((uv.y * vFreq + vTime) * 6.28318);
    float wave3 = sin((uv.x + uv.y) * dFreq + dTime * 3.14159);
    
    // Combine wave patterns
    float combinedWave = (wave1 + wave2 + wave3) / 3.0;
    
    // Create gl_FragColor gradient based on wave position
    vec3 waveColor = rainbow(combinedWave * 0.5 + 0.5);
    
    // Create pulsing alpha based on wave intensity
    float waveAlpha = smoothstep(0.3, 0.7, abs(combinedWave));
    
    // Create moving wave lines
    float travelingWave = 
        sin(uv.x * 20.0 + uTime * 5.0) * 
        sin(uv.y * 20.0 - uTime * 3.0) * 
        sin(uTime * 2.0);
    
    // Mix original texture with wave colors
    vec4 finalColor = original;
    finalColor.rgb = mix(
        finalColor.rgb,
        waveColor * (1.0 + travelingWave * 0.5),
        waveAlpha * 0.7
    );
    
    // Add edge glow
    float edgeGlow = smoothstep(0.8, 0.0, length(uv - 0.5));
    finalColor.rgb += waveColor * edgeGlow * 0.3;
    
    return finalColor;
}

void main(void) {
    vec2 uv = vUV;
    
    // Create texture distortion waves
    vec2 offset = vec2(
        sin(uTime + uv.y * 5.0) * 0.02,
        cos(uTime * 0.8 + uv.x * 4.0) * 0.02
    );
    
    // Get original texture gl_FragColor
    vec4 original = texture2D(uTex, uv + offset);
    
    // Apply wave effects
    gl_FragColor = waveEffect(uv, original);
    
    // Add chromatic aberration
    gl_FragColor.r = texture2D(uTex, uv + offset * 0.3).r;
    gl_FragColor.b = texture2D(uTex, uv - offset * 0.3).b;

    gl_FragColor = sin(gl_FragColor * pingPong(uTime, 10.0));    

    // Maintain alpha
    gl_FragColor.a = original.a;
}