/* Adapted for MasterX from MXVK shaders/C/crystalball.glsl. */
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vUV;

uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

void main(void) {
    float aspectRatio = uResolution.x / uResolution.y;
    vec2 correctedCenter = vec2(0.5, 0.5 / aspectRatio);
    vec2 adjustedTC = vUV;
    adjustedTC.y /= aspectRatio;
    vec2 toCenter = adjustedTC - correctedCenter;
    float dist = length(toCenter) * aspectRatio;
    float zoomRange = 0.1 + (0.5 + 0.5 * sin(uTime * 2.0)) * 6.0;
    float dynamicRadius = 0.2 * zoomRange;
    if (dist < dynamicRadius) {
        float refractStrength = 0.5 * zoomRange;
        vec2 refractTC = toCenter * (1.0 - refractStrength * sqrt(1.0 - (dist / dynamicRadius))) / dist;
        refractTC.y *= aspectRatio;
        gl_FragColor= texture2D(uTex, correctedCenter + refractTC);
    } else {
        gl_FragColor= texture2D(uTex, adjustedTC);
    }
}
