#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;
void main() {
    vec2 uv = vUV;
    vec2 center = vec2(0.5, 0.5);
    vec2 offset = uv - center;

    float fractalFactor = sin(length(offset) * 10.0 + uTime * 2.0) * 0.1;
    vec2 fractalUV = uv + fractalFactor * normalize(offset);
    float grid = abs(sin(fractalUV.x * 50.0) * sin(fractalUV.y * 50.0));
    grid = step(0.7, grid);
    float angle = atan(offset.y, offset.x) + fractalFactor * sin(uTime);
    float radius = length(offset);
    vec2 swirlUV = center + radius * vec2(cos(angle), sin(angle));

    vec2 combinedUV = mix(swirlUV, fractalUV, 0.5);
    vec4 texColor = texture2D(uTex, combinedUV);
    vec3 rainbow = vec3(0.5 + 0.5 * sin(uTime + texColor.r),
                        0.5 + 0.5 * sin(uTime + texColor.g + 2.0),
                        0.5 + 0.5 * sin(uTime + texColor.b + 4.0));

    vec3 finalColor = mix(texColor.rgb * rainbow, vec3(grid), 0.3);

    gl_FragColor = vec4(finalColor, texColor.a);
}

