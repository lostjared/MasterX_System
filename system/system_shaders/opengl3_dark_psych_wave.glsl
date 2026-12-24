#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform float uTime;
uniform vec2 uResolution;
uniform sampler2D uTex;

vec3 rainbow(float t) {
    t = fract(t);
    float r = abs(t * 6.0 - 3.0) - 1.0;
    float g = 2.0 - abs(t * 6.0 - 2.0);
    float b = 2.0 - abs(t * 6.0 - 4.0);
    return clamp(vec3(r, g, b), 0.0, 1.0);
}

void main(void) {
    vec2 uv = (vUV - 0.5) * 2.0;
    uv.x *= uResolution.x / uResolution.y;
    float time = uTime * 0.5;
    float sine1 = sin(uv.x * 10.0 + time) * cos(uv.y * 10.0 + time);
    float sine2 = sin(uv.y * 15.0 - time) * cos(uv.x * 15.0 - time);
    float sine3 = sin(sqrt(uv.x * uv.x + uv.y * uv.y) * 20.0 + time);
    float pattern = sine1 + sine2 + sine3;
    float colorIntensity = pattern * 0.5 + 0.5;
    vec3 psychedelicColor = vec3(
        sin(colorIntensity * 6.28318 + 0.0) * 0.5 + 0.5,
        sin(colorIntensity * 6.28318 + 2.09439) * 0.5 + 0.5,
        sin(colorIntensity * 6.28318 + 4.18879) * 0.5 + 0.5
    );

    uv = vUV * 2.0 - 1.0;
    float t = mod(uTime, 20);
    uv.y *= uResolution.y / uResolution.x;
    float angle = atan(uv.y, uv.x) + t * 20.0;
    vec3 rainbowColor = rainbow(angle / (2.0 * 3.14159));
    vec4 originalColor = texture2D(uTex, vUV);
    vec3 blendedColor = mix(originalColor.rgb, rainbowColor, 0.5);
    vec4 finalColor = vec4(sin(blendedColor * t), originalColor.a);

    finalColor = mix(finalColor, vec4(psychedelicColor, 1.0), 0.5);

    vec2 normCoord = ((gl_FragCoord.xy / uResolution.xy) * 2.0 - 1.0) * vec2(uResolution.x / uResolution.y, 1.0);
    float distanceFromCenter = length(normCoord);
    float wave = sin(distanceFromCenter * 12.0 - uTime * 4.0);
    vec2 tcAdjusted = vUV + (normCoord * 0.301 * wave);
    vec4 textureColor = texture2D(uTex, tcAdjusted);

    gl_FragColor = mix(textureColor, finalColor, 0.5);
}
