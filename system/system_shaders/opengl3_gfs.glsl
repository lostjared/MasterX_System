#version 130
uniform sampler2D uTex;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform vec2 uResolution;
uniform float uTime;
void main() {
    vec2 uv = gl_FragCoord.xy / uResolution;

    vec2 centeredUV = (uv - 0.5) * 2.0;

    float zoom = 1.0 + 0.5 * sin(uTime);
    centeredUV *= zoom;

    float angle = uTime * 1.5 * zoom;
    float cosA = cos(angle);
    float sinA = sin(angle);
    centeredUV = vec2(
        cosA * centeredUV.x - sinA * centeredUV.y,
        sinA * centeredUV.x + cosA * centeredUV.y
    );

    float prismAngle = atan(centeredUV.y, centeredUV.x);
    float radius = length(centeredUV);

    float prismEffect = sin(prismAngle * 3.0) * 0.1;
    vec2 refractedUV = vec2(
        centeredUV.x + prismEffect * cos(prismAngle),
        centeredUV.y + prismEffect * sin(prismAngle)
    );

    refractedUV = refractedUV * 0.5 + 0.5;

    vec4 texColorPrism = texture2D(uTex, refractedUV);
    vec4 texColorOriginal = texture2D(uTex, uv);

    float blendFactor = smoothstep(0.5, 0.7, radius);
    gl_FragColor = mix(texColorOriginal, texColorPrism, 1.0 - blendFactor);
}
