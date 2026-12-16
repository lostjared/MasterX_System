/*
Adapted for MasterX from MXVK shaders/G/gem_metal.glsl.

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

// Precise spectral palette to match the pinks and cyans in your image
vec3 palette(float t) {
    vec3 a = vec3(0.5, 0.5, 0.5);
    vec3 b = vec3(0.5, 0.5, 0.5);
    vec3 c = vec3(1.0, 1.0, 1.0);
    vec3 d = vec3(0.3, 0.2, 0.2);
    return a + b * cos(6.28318 * (c * t + d));
}

void main(void) {
    // 1. Center coordinates
    vec2 uv = vUV * 2.0 - 1.0;
    uv.x *= uResolution.x / uResolution.y;

    // 2. Geometry: Distance and Angle
    float r = length(uv);
    float angle = atan(uv.y, uv.x);

    // 3. The "Zig-Zag" Ripple (The high complexity part)
    // We add a sine wave to the radius based on the angle to get those jagged edges
    float ripples = sin(angle * 12.0 + uTime) * 0.05;
    float dist = r + ripples;

    // 4. Create the Ring Pattern
    // This creates the repeating concentric circles seen in your image
    float ringPattern = sin(dist * 25.0 - uTime * 3.0);
    
    // 5. Controlled Texture Distortion
    // We only nudge the UVs slightly along the ring lines
    vec2 distortedUV = vUV + (uv / r) * ringPattern * 0.02;
    vec4 tex = texture2D(uTex, distortedUV);

    // 6. Color Synthesis
    // Map the rings to the spectrum
    vec3 ringColor = palette(dist * 2.0 - uTime * 0.5);
    
    // Add the "Hot Center" glow from your image
    float centerGlow = exp(-r * 4.0) * 1.2;
    
    // 7. Final Mix
    // We blend the texture with the rings, keeping the texture recognizable
    vec3 finalRGB = mix(tex.rgb, ringColor, 0.4);
    finalRGB += centerGlow * vec3(1.0, 0.95, 0.8); // Warm white core
    
    // Sharpen the bands slightly for that "digital" look
    finalRGB *= (0.8 + 0.2 * ringPattern);

    gl_FragColor = vec4(finalRGB, 1.0);
}
