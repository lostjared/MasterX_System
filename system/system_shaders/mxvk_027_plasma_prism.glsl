/* Adapted for MasterX from MXVK shaders/P/plasma_prism.glsl. */
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vUV;

uniform float uTime;
uniform vec2 uResolution;
uniform sampler2D uTex;

float PI = 3.1415926535897932384626433832795;

void main() {
    vec2 uv = (vUV - 0.5) * 2.0;
    uv.x *= uResolution.x / uResolution.y;
    
    float plasma = 0.0;
    plasma += sin((uv.x + uTime) * 5.0);
    plasma += sin((uv.y + uTime) * 5.0);
    plasma += sin((uv.x + uv.y + uTime) * 5.0);
    plasma += cos(length(uv + uTime) * 10.0);
    plasma *= 0.25;

    vec3 baseColor;
    baseColor.r = cos(plasma * PI + uTime * 0.2) * 0.5 + 0.5;
    baseColor.g = sin(plasma * PI + uTime * 0.2) * 0.5 + 0.5;
    baseColor.b = sin(plasma * PI + uTime * 0.4) * 0.5 + 0.5;

    float dispersion = 0.02;
    vec3 prismColor;
    prismColor.r = texture2D(uTex, vUV + vec2(dispersion, 0.0)).r;
    prismColor.g = texture2D(uTex, vUV).g;
    prismColor.b = texture2D(uTex, vUV - vec2(dispersion, 0.0)).b;

    gl_FragColor= vec4(mix(baseColor, prismColor, 0.6), 1.0);
}

