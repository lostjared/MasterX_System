#version 450
layout(location = 0) in vec3 normal;
layout(location = 1) in vec4 paint;
layout(location = 0) out vec4 color;

// Five columns, seven rows per digit. Orient the number toward the player
// so the two groups remain identifiable from any orbit or zoom.
const int glyph[50] = int[](
    62,65,65,65,62, 0,66,127,64,0, 98,81,73,73,70, 34,65,73,73,54,
    24,20,18,127,16, 39,69,69,69,57, 62,73,73,73,50, 1,113,9,5,3,
    54,73,73,73,54, 38,73,73,73,62
);

float digit(vec2 p, int number) {
    ivec2 cell = ivec2(floor(p * vec2(10.0, -10.0) + vec2(2.5, 3.5)));
    if (cell.x < 0 || cell.x >= 5 || cell.y < 0 || cell.y >= 7)
        return 0.0;
    return float((glyph[number * 5 + cell.x] >> cell.y) & 1);
}

float ink(vec2 p, int number) {
    if (number < 10)
        return digit(p, number);
    p.x *= 1.45;
    return digit(p + vec2(0.29, 0), 1) + digit(p - vec2(0.29, 0), number - 10);
}

void main() {
    vec3 n = normalize(normal);
    int number = int(paint.w + 0.5);
    vec3 base = paint.rgb;
    if (number > 8)
        base = mix(base, vec3(1.0, 0.97, 0.89), smoothstep(0.52, 0.59, abs(n.y + n.x * 0.19)));
    float light = max(0.0, dot(n, normalize(vec3(-0.35, 0.78, 0.65))));
    vec3 enamel = base * (0.52 + light * 0.68) + vec3(0.07) * n.z;
    if (number > 0) {
        vec2 d = min(fwidth(n.xy), vec2(0.15)) * 0.24;
        float text = 0.25 * (ink(n.xy + d, number) + ink(n.xy - d, number) +
                             ink(n.xy + vec2(d.x, -d.y), number) + ink(n.xy + vec2(-d.x, d.y), number));
        enamel = mix(enamel, vec3(0.99 - 0.96 * text), 1.0 - smoothstep(0.47, 0.53, length(n.xy)));
    }
    float shine = pow(max(0.0, dot(n, normalize(vec3(-0.45, 0.68, 0.85)))), 70.0);
    color = vec4(enamel + vec3(0.95, 0.91, 0.78) * shine, 1.0);
}
