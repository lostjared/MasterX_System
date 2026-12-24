#version 130
in vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

#define PI 3.14159265359
#define TAU 6.28318530718

mat2 rotate(float angle) {
    float s = sin(angle);
    float c = cos(angle);
    return mat2(c, -s, s, c);
}

vec3 hsv2rgb(vec3 c) {
    vec4 K = vec4(1.0, 2.0/3.0, 1.0/3.0, 3.0);
    vec3 p = abs(fract(c.xxx + K.xyz) * 6.0 - K.www);
    return c.z * mix(K.xxx, clamp(p - K.xxx, 0.0, 1.0), c.y);
}

vec2 waveDistort(vec2 uv, float intensity) {
    vec2 d = vec2(0.0);
    d.x = intensity * sin(uv.y * 5.0 + uTime * 2.0) * cos(uv.x * 3.0 + uTime);
    d.y = intensity * cos(uv.x * 4.0 + uTime * 1.5) * sin(uv.y * 2.0 + uTime);
    return uv + d * 0.1;
}

vec3 chromaticAberration(sampler2D tex, vec2 uv, float amount) {
    float r = texture2D(tex, uv + vec2(amount, 0.0)).r;
    float g = texture2D(tex, uv).g;
    float b = texture2D(tex, uv - vec2(amount, 0.0)).b;
    return vec3(r, g, b);
}

void main() {
    // Normalized pixel coordinates
    vec2 uv = vUV;
    
    // Create dynamic wave distortion
    vec2 distortedUV = waveDistort(uv, 1.0 + sin(uTime * 0.5));
    
    // Add rotating distortion
    distortedUV -= vec2(0.5);
    distortedUV *= rotate(uTime * 0.3);
    distortedUV += vec2(0.5);
    
    // Get base texture color with chromatic aberration
    vec3 texColor = chromaticAberration(uTex, distortedUV, 0.005 * (1.0 + sin(uTime)));
    
    // Create color phase shift
    float hueShift = 0.5 * sin(uTime * 0.3) + 0.5 * sin(uv.x * 10.0 + uTime);
    vec3 rainbow = hsv2rgb(vec3(fract(uTime * 0.1 + uv.x * 0.5 + uv.y * 0.3), 0.8, 0.6));
    
    // Create pulsing wave pattern
    float wave = 0.5 + 0.5 * sin(uv.x * 20.0 + uTime * 5.0) * 
                        cos(uv.y * 15.0 + uTime * 4.0);
    
    // Combine texture with color effects
    vec3 finalColor = texColor * (1.0 + wave * 0.5) + rainbow * wave * 0.3;
    
    // Add scanline effect
    float scanline = 0.9 + 0.1 * sin(uv.y * uResolution.y * 1.5 + uTime * 10.0);
    finalColor *= scanline;
    
    // Add vignette
    vec2 vigUV = uv * (1.0 - uv) * 2.0;
    float vignette = pow(vigUV.x * vigUV.y * 15.0, 0.3);
    finalColor *= vignette;
    
    gl_FragColor = vec4(finalColor, 1.0);
}