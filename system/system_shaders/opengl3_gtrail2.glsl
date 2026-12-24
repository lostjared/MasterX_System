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
    
    vec2 trailOffset1 = vec2(0.02, 0.03) * sin(uTime + length(uv - 0.5) * 10.0);
    vec2 trailOffset2 = vec2(-0.03, 0.02) * cos(uTime * 1.5 + length(uv - 0.5) * 15.0);
    vec2 trailOffset3 = vec2(0.01, -0.01) * sin(uTime * 3.0);
    
    vec3 trail1 = texture2D(uTex, uv + trailOffset1).rgb * 0.7;
    vec3 trail2 = texture2D(uTex, uv + trailOffset2).rgb * 0.5;
    vec3 trail3 = texture2D(uTex, uv + trailOffset3).rgb * 0.3;

    vec3 intenseTrail = trail1 + trail2 + trail3;
    vec3 vibrantShift = vec3(
        0.5 + 0.5 * sin(uTime + uv.x * 20.0),
        0.5 + 0.5 * cos(uTime + uv.y * 20.0),
        0.5 + 0.5 * sin(uTime + uv.x * uv.y * 20.0)
    );

    vec3 finalColor = mix(intenseTrail, vibrantShift, 0.6);
    gl_FragColor = vec4(sin(finalColor * (pingPong(uTime, 8.0) + 2.0)), texColor.a);
}

