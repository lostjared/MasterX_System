#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.

uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

vec3 getRainbowColor(float position) {
    float r = sin(position + 0.0) * 0.5 + 0.5;
    float g = sin(position + 2.0) * 0.5 + 0.5;
    float b = sin(position + 4.0) * 0.5 + 0.5;
    return vec3(r, g, b);
}

float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}


void main(void) {
    float time_t = pingPong(uTime, 10.0) + 2.0;
    float wave = sin(vUV.y * 10.0 + uTime) * 0.05;
    vec2 new_tc = vec2(vUV.x + wave, vUV.y);
    vec4 texColor = texture2D(uTex, new_tc);
    
    float spiralPosX = vUV.x * cos(uTime) - vUV.y * sin(uTime);
    float spiralPosY = vUV.x * sin(uTime) + vUV.y * cos(uTime);
    
    float rainbowPos = sqrt(spiralPosX * spiralPosX + spiralPosY * spiralPosY) * 10.0 + uTime * 5.0;
    
    vec3 rainbowColor = getRainbowColor(sin(rainbowPos * time_t));
    
    gl_FragColor = sin(vec4(mix(texColor.rgb, rainbowColor, 0.5), texColor.a) * time_t);
    gl_FragColor.a = 1.0;
}
