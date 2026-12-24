#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

// Simple hash for pseudo-random crack generation
float hash(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}

// Voronoi for crack-like cells
float voronoi(vec2 uv) {
    vec2 g = floor(uv);
    vec2 f = fract(uv);
    float res = 8.0;
    for (int y=-1; y<=1; y++) {
        for (int x=-1; x<=1; x++) {
            vec2 lattice = vec2(x,y);
            vec2 p = hash(g+lattice) * vec2(0.5+0.5*sin(uTime*0.2));
            vec2 diff = lattice + p - f;
            float d = length(diff);
            res = min(res, d);
        }
    }
    return res;
}

void main(void) {
    vec2 uv = vUV * uResolution.xy / min(uResolution.x, uResolution.y);

    // Crack mask that spreads with time
    float cracks = smoothstep(0.05, 0.15, voronoi(uv * (2.0 + 0.5*sin(uTime*0.1))));

    // Distortion based on crack intensity
    vec2 offset = vec2(cos(uv.y*20.0 + uTime*0.5), sin(uv.x*20.0 - uTime*0.5)) 
                  * (1.0 - cracks) * 0.02;

    // Sample texture with refracted coords
    vec4 texCol = texture2D(uTex, vUV + offset);

    // Blend cracks as dark fracture lines
    vec3 crackColor = mix(vec3(0.0), texCol.rgb, cracks);

    gl_FragColor = vec4(crackColor, 1.0);
}
