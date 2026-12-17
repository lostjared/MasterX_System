/* Fractal Studio fragment shader, adapted from the GPL-3.0 fractal-studio project. */
#ifdef GL_ES
precision highp float;
#endif

varying vec2 vUV;
uniform vec2 uCenter;
uniform vec2 uJulia;
uniform float uZoom;
uniform float uIterations;
uniform float uFractalType;
uniform float uPalette;
uniform float uPhase;

float randomColor(float n) {
    return fract(sin(n) * 43758.5453123);
}

vec3 palette(int n, int limit) {
    if (n == limit)
        return vec3(0.0);
    float t = float(n) / float(limit);
    if (uPalette < 0.5) {
        float seed = float(n) + uPhase;
        return vec3(randomColor(seed), randomColor(seed + 1.0), randomColor(seed + 2.0));
    }
    if (uPalette < 1.5) return vec3(t, t*t, t*t*t);
    if (uPalette < 2.5) return vec3(0.0, t*0.5, t);
    if (uPalette < 3.5) return vec3(t*0.8 + 0.2, t*0.3, t*0.9);
    if (uPalette < 4.5) return vec3(t);
    return sin(vec3(0.0, 2.09, 4.18) + t * 6.28 + uPhase) * 0.5 + 0.5;
}

void main() {
    vec2 uv = vec2(vUV.x, 1.0 - vUV.y);
    vec2 c = uCenter + (uv - 0.5) / uZoom;
    vec2 z = vec2(0.0);
    int type = int(uFractalType);
    if (type == 1) {
        z = c;
        c = uJulia;
    }
    int limit = int(uIterations);
    int n = 0;
    for (int i = 0; i < 1000; ++i) {
        if (i >= limit) break;
        if (type == 2) z = abs(z);
        float imaginary = 2.0 * z.x * z.y;
        if (type == 3) imaginary = -imaginary;
        z = vec2(z.x * z.x - z.y * z.y, imaginary) + c;
        if (dot(z, z) > 4.0) break;
        ++n;
    }
    gl_FragColor = vec4(palette(n, limit), 1.0);
}

