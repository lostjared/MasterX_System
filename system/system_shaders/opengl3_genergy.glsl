#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
void main() {
    vec2 uv = gl_FragCoord.xy / uResolution;
    vec4 texColor = texture2D(uTex, uv);

    float pulse = 0.5 + 0.5 * sin(uTime * 4.0);
    
    vec2 trailOffset1 = vec2(0.02, 0.03) * sin(uTime * 3.0 + length(uv - 0.5) * 15.0) * pulse;
    vec2 trailOffset2 = vec2(-0.03, 0.02) * cos(uTime * 2.0 + length(uv - 0.5) * 20.0) * pulse;
    vec2 trailOffset3 = vec2(0.01, -0.01) * sin(uTime * 5.0) * (1.0 - pulse);

    vec3 trail1 = texture2D(uTex, uv + trailOffset1).rgb * 0.7;
    vec3 trail2 = texture2D(uTex, uv + trailOffset2).rgb * 0.5;
    vec3 trail3 = texture2D(uTex, uv + trailOffset3).rgb * 0.3;

    vec3 energyGlow = vec3(
        0.5 + 0.5 * sin(uTime + uv.x * 25.0),
        0.5 + 0.5 * cos(uTime * 1.2 + uv.y * 25.0),
        0.5 + 0.5 * sin(uTime * 0.8 + uv.x * uv.y * 25.0)
    );

    vec3 finalColor = mix(trail1 + trail2 + trail3, energyGlow, 0.6);
    finalColor *= 0.8 + 0.2 * sin(uTime * 6.0 + length(uv - 0.5) * 10.0);

    gl_FragColor = vec4(finalColor, texColor.a);
}

