/* Adapted for MasterX from MXVK shaders/M/mirror-code-x-kaleido-twelve.glsl. */
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vUV;


uniform sampler2D uTex;
uniform vec2 uResolution;

const float PI = 3.14159265359;

void main() {
    float aspect = uResolution.x / max(uResolution.y, 1.0);
    vec2 p = (vUV - 0.5) * vec2(aspect, 1.0);
    float radius = length(p);
    float sector = 2.0 * PI / 12.0;
    float angle = abs(mod(atan(p.y, p.x) + 0.5 * sector, sector) - 0.5 * sector);
    p = radius * vec2(cos(angle), sin(angle));
    vec2 uv = p / vec2(aspect, 1.0) + 0.5;
    gl_FragColor= texture2D(uTex, uv);
}
