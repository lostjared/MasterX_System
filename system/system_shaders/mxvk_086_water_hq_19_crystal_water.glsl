/* Adapted for MasterX from MXVK shaders/W/water_hq_19_crystal_water.glsl. */
#ifdef GL_ES
precision mediump float;
#endif
varying vec2 vUV;

uniform sampler2D uTex;
uniform float uTime;

float hash21(vec2 p) {
    return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453);
}
vec2 hash22(vec2 p) {
    return vec2(hash21(p), hash21(p + 19.19));
}
vec2 safeUV(vec2 p) {
    return 1.0 - abs(mod(p, 2.0) - 1.0);
}

void main(void) {
    vec2 p = vUV * 9.0, id = floor(p), f = fract(p);
    float best = 10.0, second = 10.0;
    vec2 nearest = vec2(0.0);
    for (int y = -1; y <= 1; y++)
        for (int x = -1; x <= 1; x++) {
            vec2 g = vec2(x, y), point = g + hash22(id + g);
            point += 0.10 * sin(uTime * 0.45 + 6.283 * hash22(id + g));
            float d = length(f - point);
            if (d < best) {
                second = best;
                best = d;
                nearest = f - point;
            } else if (d < second) {
                second = d;
            }
        }
    float edge = 1.0 - smoothstep(0.0, 0.10, second - best);
    vec2 uv = safeUV(vUV + normalize(nearest + vec2(1e-5)) * (0.008 + best * 0.006));
    vec4 src = texture2D(uTex, uv);
    vec3 rgb = src.rgb * vec3(0.91, 1.00, 1.04) + vec3(0.18, 0.31, 0.35) * edge * 0.38;
    gl_FragColor= vec4(rgb, texture2D(uTex, vUV).a);
}
