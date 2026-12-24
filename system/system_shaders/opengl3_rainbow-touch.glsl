#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec3 rainbow(vec2 uv, float offset) {
    float rainbowFactor = sin(offset + uv.x * 10.0) * 0.5 + 0.5;
    return vec3(
        sin(rainbowFactor * 3.0 + 0.0),
        sin(rainbowFactor * 3.0 + 2.0),
        sin(rainbowFactor * 3.0 + 4.0)
    );
}

void main(void) {
    vec4 texColor = texture2D(uTex, vUV);
    
    float phase = mod(uTime, 6.0);
    float t = fract(uTime / 2.0);
    vec2 uv = vUV;
    vec3 rainbowColor;

    float angle = mix(0.0, 6.28318, t);


    uv += vec2(sin(angle + length(uv) * 10.0), cos(angle + length(uv) * 10.0)) * 0.1;
    
    
    rainbowColor = rainbow(uv, uTime);
    
    gl_FragColor = vec4(texColor.rgb + rainbowColor * 0.5, texColor.a);
}
