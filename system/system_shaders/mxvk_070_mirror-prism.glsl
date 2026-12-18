/* Adapted for MasterX from MXVK shaders/M/mirror-prism.glsl. */
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vUV;

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    vec2 uv = 1.0 - abs(1.0 - 2.0 * vUV);
    uv = uv - floor(uv);     
    gl_FragColor= texture2D(uTex, uv);
    float radius = 1.0;
    vec2 center = uResolution * 0.5;
    vec2 texCoord = uv * uResolution;
    vec2 delta = texCoord - center;
    float dist = length(delta);
    float maxRadius = min(uResolution.x, uResolution.y) * radius;

    if (dist < maxRadius) {
        float scaleFactor = 1.0 - pow(dist / maxRadius, 2.0);
        vec2 direction = normalize(delta);
        float offsetR = 0.015;
        float offsetG = 0.0;
        float offsetB = -0.015;

        vec2 texCoordR = center + delta * scaleFactor + direction * offsetR * maxRadius;
        vec2 texCoordG = center + delta * scaleFactor + direction * offsetG * maxRadius;
        vec2 texCoordB = center + delta * scaleFactor + direction * offsetB * maxRadius;

        texCoordR /= uResolution;
        texCoordG /= uResolution;
        texCoordB /= uResolution;
        texCoordR = clamp(texCoordR, 0.0, 1.0);
        texCoordG = clamp(texCoordG, 0.0, 1.0);
        texCoordB = clamp(texCoordB, 0.0, 1.0);
        float r = texture2D(uTex, texCoordR).r;
        float g = texture2D(uTex, texCoordG).g;
        float b = texture2D(uTex, texCoordB).b;
        gl_FragColor= vec4(r, g, b, 1.0);
    } else {
        vec2 newTexCoord = clamp(vUV, 0.0, 1.0);
        gl_FragColor= texture2D(uTex, newTexCoord);
    }
}

