/*
Adapted for MasterX from MXVK shaders/C/color-bloom.glsl.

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

void main(void) {
    vec2 uv = vUV * uResolution / vec2(uResolution.y);
    float time = uTime * 0.5;
    float angle = time;
    vec2 center = vec2(0.5, 0.5) * uResolution / vec2(uResolution.y);
    vec2 toCenter = uv - center;
    float radius = length(toCenter);
    float theta = atan(toCenter.y, toCenter.x) + time;
    float pattern = abs(sin(12.0 * theta) * cos(12.0 * radius));
    
    // Sample the texture at the current UV coordinates
    vec4 texColor = texture2D(uTex, vUV);
    
    // Determine the brightness of the pixel
    float brightness = dot(texColor.rgb, vec3(0.299, 0.587, 0.114));
    
    // Apply a simple threshold for bright pixels to determine blooming effect
    float bloomThreshold = 0.6; // You can adjust this value to control the sensitivity of the bloom
    vec3 bloomColor = texColor.rgb * pattern;
    vec3 finalColor = mix(texColor.rgb, bloomColor, smoothstep(bloomThreshold - 0.1, bloomThreshold + 0.1, brightness)).rgb;
    
    // Output the final color
    gl_FragColor = vec4(finalColor, texColor.a);
}
