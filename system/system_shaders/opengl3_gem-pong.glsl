#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

// Standard Ping-Pong function
float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}

// Neon Palette Generator
vec3 neonGradient(float t) {
    return 0.5 + 0.5 * cos(6.28318 * (t + vec3(0.0, 0.33, 0.67)));
}

void main(void) {
    // 1. Center and Aspect Ratio
    vec2 uv = (vUV * 2.0 - 1.0);
    float aspect = uResolution.x / uResolution.y;
    uv.x *= aspect;

    // 2. Sphere Projection
    float d = length(uv);
    float radius = 0.85; // Sphere boundary
    
    // Mask for the sphere shape
    float mask = smoothstep(radius, radius - 0.01, d);
    
    // Calculate Sphere Depth (Z) and Spherical UVs
    float z = sqrt(max(0.0, radius * radius - d * d));
    vec3 normal = normalize(vec3(uv, z));
    
    // 3. Spiral Animation Logic (Ping-Ponging)
    // T1 oscillates the rotation speed
    float t1 = pingPong(uTime * 0.4, 4.0);
    // T2 oscillates the spiral tightness
    float t2 = pingPong(uTime * 0.2, 5.0) - 2.5;

    float angle = atan(uv.y, uv.x);
    // The "Spiral" factor: combining angle, radius, and oscillating time
    float spiral = angle + (t2 * log(d + 0.1)) + t1;

    // 4. Color and Strobing
    vec3 spiralColor = neonGradient(spiral * 0.5);
    
    // Add some "shading" to make it look like a sphere
    float diffuse = max(dot(normal, normalize(vec3(1.0, 1.0, 1.0))), 0.0);
    float specular = pow(max(dot(reflect(vec3(-0.5, -0.5, -1.0), normal), vec3(0,0,1)), 0.0), 20.0);

    // 5. Sampling the original texture with a "Ping-Pong" blur effect
    float blurAmt = pingPong(uTime * 0.1, 1.0);
    vec4 tex = texture2D(uTex, vUV + (normal.xy * 0.05 * blurAmt));
    
    // 6. Final Composition
    vec3 finalRGB = spiralColor * (diffuse + 0.4) + (specular * 0.5);
    
    // Mix the spiral sphere with the blurred background texture
    vec3 background = tex.rgb * 0.3; // Dimmed background
    vec3 result = mix(background, finalRGB, mask);
    
    // Add a glowing "Aura" ring at the edge
    float edgeGlow = smoothstep(radius + 0.05, radius - 0.05, d) * (1.0 - mask);
    result += neonGradient(uTime * 0.2) * edgeGlow * 0.5;

    gl_FragColor = vec4(result, 1.0);
}