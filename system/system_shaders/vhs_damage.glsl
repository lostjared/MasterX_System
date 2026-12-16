/*
Adapted for MasterX from MXVK shaders/V/vhs_damage.glsl.

MIT License

Copyright (c) 2026 Jared Bruni

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
*/

#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

varying vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

// Random function for noise effects
float rand(vec2 co) {
    return fract(sin(dot(co.xy, vec2(12.9898,78.233))) * 43758.5453);
}

// Chromatic aberration effect
vec3 chromaticAberration(vec2 uv, float intensity) {
    float r = texture2D(uTex, uv + vec2(intensity, 0.0)).r;
    float g = texture2D(uTex, uv).g;
    float b = texture2D(uTex, uv - vec2(intensity, 0.0)).b;
    return vec3(r, g, b);
}

void main(void) {
    vec2 uv = vUV;
    
    // Tape stretch/wobble
    uv.y += sin(uTime * 2.0 + uv.x * 20.0) * 0.005;
    
    // Vertical jitter
    float vjitter = (rand(vec2(uTime)) - 0.5) * 0.02;
    uv.y = mod(uv.y + vjitter, 1.0);
    
    // Horizontal jitter
    uv.x += sin(uTime * 10.0) * 0.005;
    
    // Head switching effect (horizontal glitch line)
    float scanLine = fract(uTime * 0.5);
    if(abs(uv.y - scanLine) < 0.005 + rand(vec2(uTime)) * 0.01) {
        uv.x += (rand(vec2(uv.y + uTime)) - 0.5) * 0.1;
    }
    
    // Chromatic aberration
    vec3 col = chromaticAberration(uv, 0.003 + rand(uv) * 0.003);
    
    // Add noise
    float noiseIntensity = 0.3;
    vec3 noise = vec3(rand(uv * uTime)) * noiseIntensity;
    col += noise;
    
    // Horizontal scan lines
    float scanLines = sin(uv.y * 800.0 + uTime * 10.0) * 0.1;
    col -= scanLines * 0.1;
    
    // Color bleed (red and blue channels lag)
    vec2 bleedOffset = vec2(0.002 + sin(uTime) * 0.001, 0.0);
    col.r = texture2D(uTex, uv + bleedOffset).r;
    col.b = texture2D(uTex, uv - bleedOffset).b;
    
    // Tape damage (random dropouts)
    if(rand(vec2(uTime * 0.1, uv.y)) > 0.99) {
        col *= 0.1 + rand(uv) * 0.5;
    }
    
    // VHS color distortion
    col = mix(col, col.grb, sin(uTime) * 0.1);
    
    // Flicker effect
    col *= 0.9 + 0.1 * rand(vec2(uTime * 0.5));
    
    // Add VHS tracking lines
    float trackLines = step(0.995, rand(vec2(uv.y * 100.0, uTime)));
    col += trackLines * 0.3;
    
    // Output final color
    gl_FragColor = vec4(col, 1.0);
    
    // Tape edge distortion
    gl_FragColor *= smoothstep(0.0, 0.1, uv.y) * smoothstep(1.0, 0.9, uv.y);
}
