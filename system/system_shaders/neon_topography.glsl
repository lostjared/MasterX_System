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

float luminance(vec3 c) {
    return dot(c, vec3(0.299, 0.587, 0.114));
}

void main(void) {
    float t = uTime * 0.8;
    vec2 px = 1.0 / max(uResolution, vec2(1.0));
    vec2 mouseUV = vec2(0.5);
    vec3 src = texture2D(uTex, vUV).rgb;
    float mouseEdge = (1.0 - smoothstep(0.0, 1.0, distance(vUV, mouseUV)));
    float l = luminance(src);
    float gx = luminance(texture2D(uTex, vUV + vec2(px.x, 0.0)).rgb) - luminance(texture2D(uTex, vUV - vec2(px.x, 0.0)).rgb);
    float gy = luminance(texture2D(uTex, vUV + vec2(0.0, px.y)).rgb) - luminance(texture2D(uTex, vUV - vec2(0.0, px.y)).rgb);
    float edge = smoothstep(0.04, 0.28, length(vec2(gx, gy)));
    float bands = smoothstep(0.88, 1.0, sin((l + vUV.y * 0.7) * 55.0 - t * 3.0) * 0.5 + 0.5);
    vec3 neon = 0.55 + 0.45 * cos(vec3(0.0, 2.2, 4.4) + l * 8.0 + t);
    vec3 c = src * 0.42 + neon * (bands * 0.55 + edge * 0.85);
    c += mouseEdge * vec3(0.1, 0.04, 0.14);
    gl_FragColor = vec4(c, 1.0);
}
