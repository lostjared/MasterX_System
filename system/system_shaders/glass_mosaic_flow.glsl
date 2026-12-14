#ifdef GL_ES
#ifdef GL_FRAGMENT_PRECISION_HIGH
precision highp float;
#else
precision mediump float;
#endif
#endif

varying vec2 vUV;
uniform sampler2D uTex;
uniform vec2 uResolution;
uniform float uTime;

float hash(vec2 p) {
    return fract(sin(dot(p, vec2(17.17, 91.71))) * 43758.5453);
}

vec2 mirrorWrap(vec2 p) {
    return abs(fract(p) * 2.0 - 1.0);
}

void main(void) {
    float t = uTime * 0.6;
    vec2 grid = vec2(18.0, 14.0);
    vec2 g = floor(vUV * grid);
    vec2 f = fract(vUV * grid) - 0.5;
    vec2 mouseUV = vec2(0.5);
    vec2 mouseCell = floor(mouseUV * grid);
    float mouseFalloff = (1.0 - smoothstep(0.0, 2.0, distance(g, mouseCell)));
    float h = hash(g);
    vec2 drift = vec2(sin(t + h * 6.283185), cos(t * 0.8 + h * 5.0));
    vec2 center = (g + 0.5 + drift * 0.22) / grid;
    center += (mouseUV - center) * mouseFalloff * 0.28;
    float bevel = 1.0 - smoothstep(0.34, 0.5, max(abs(f.x), abs(f.y)));
    vec2 refractUv = vUV + (center - vUV) * (0.25 + 0.4 * bevel);
    refractUv += normalize(f + 0.001) * 0.018 * sin(h * 8.0 + t * 3.0);
    vec3 c = texture2D(uTex, mirrorWrap(refractUv)).rgb;
    vec3 shine = vec3(0.8, 0.95, 1.0) * pow(bevel, 6.0) * (0.35 + h * 0.45);
    gl_FragColor = vec4(c * (0.72 + bevel * 0.45) + shine, 1.0);
}
