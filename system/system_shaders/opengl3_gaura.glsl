#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
float pingPong(float x, float length) {
    float modVal = mod(x, length * 2.0);
    return modVal <= length ? modVal : length * 2.0 - modVal;
}


void main() {
    vec2 uv = gl_FragCoord.xy / uResolution;
    vec4 texColor = texture2D(uTex, uv);

    float pulse = 0.5 + 0.5 * sin(uTime * 3.0);

    vec2 offset1 = vec2(0.01, 0.02) * sin(uTime + length(uv - 0.5) * 20.0);
    vec2 offset2 = vec2(-0.02, 0.01) * cos(uTime * 1.5 + length(uv - 0.5) * 15.0);
    vec2 offset3 = vec2(0.03, -0.03) * sin(uTime * 5.0);

    vec3 aura1 = texture2D(uTex, uv + offset1).rgb * 0.6;
    vec3 aura2 = texture2D(uTex, uv + offset2).rgb * 0.4;
    vec3 aura3 = texture2D(uTex, uv + offset3).rgb * 0.3;

    vec3 strobingGradient = vec3(
        0.5 + 0.5 * sin(uTime + uv.x * 10.0),
        0.5 + 0.5 * cos(uTime + uv.y * 10.0),
        0.5 + 0.5 * sin(uTime + (uv.x + uv.y) * 10.0)
    );

    vec3 auraGlow = mix(aura1 + aura2 + aura3, strobingGradient, 0.5);
    float auraStrength = 0.4 + 0.3 * sin(uTime * 4.0 + length(uv - 0.5) * 10.0);

    vec3 finalAura = auraGlow * auraStrength;
    gl_FragColor = vec4(sin(finalAura * (pingPong(uTime, 8.0) + 2.0)), 0.5 * texColor.a);
}

