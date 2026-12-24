#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main() {
		 vec2 uv = 1.0 - abs(1.0 - 2.0 * vUV);
    uv = uv - floor(uv);     
    float angle = atan(uv.y, uv.x);
    float radius = length(uv);
    
    float spiral = angle + radius * 5.0 - uTime;
    float reflection = mod(spiral, 3.14159 * 2.0);
    
    vec2 spiralUV = vec2(cos(spiral), sin(spiral)) * radius + 0.5;
    vec2 reflectUV = vec2(cos(reflection), sin(reflection)) * radius + 0.5;

    vec4 gradientColor = vec4(0.5 + 0.5 * cos(uTime + radius * 10.0), 0.5 + 0.5 * sin(uTime + radius * 10.0), 0.5 + 0.5 * cos(uTime - radius * 10.0), 1.0);
    vec4 textureColor = texture2D(uTex, reflectUV);
    
    gl_FragColor = mix(gradientColor, textureColor, 0.5);
}
