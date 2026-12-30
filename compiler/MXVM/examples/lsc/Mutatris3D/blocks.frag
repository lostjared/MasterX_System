#version 450
layout(location = 0) in vec3 local;
layout(location = 1) in vec3 lightNormal;
layout(location = 2) flat in int code;
layout(location = 0) out vec4 color;

const vec3 paints[8] = vec3[](
    vec3(0), vec3(1,.21,.29), vec3(1,.53,.08), vec3(1,.87,.12),
    vec3(.18,.93,.45), vec3(.03,.81,1), vec3(.32,.44,1), vec3(.88,.29,1)
);

// Distinct recessed symbols keep the seven colours legible in small cells.
float emblem(int id, vec2 p) {
    vec2 a = abs(p);
    if (id == 1) return length(p) - .146;
    if (id == 2) return max(a.x, a.y) - .136;
    if (id == 3) return max(a.x * .92 + p.y * .56, -p.y) - .106;
    if (id == 4) return max(min(a.x,a.y) - .058, max(a.x,a.y) - .19);
    if (id == 5) return a.x + a.y - .202;
    if (id == 6) return max(abs(a.x - .097) - .048, a.y - .16);
    return abs(length(p) - .148) - .052;
}

void main() {
    int id = code & 7;
    vec3 base = paints[id];
    vec3 n = normalize(lightNormal);
    float light = max(0., dot(n, normalize(vec3(-.48,.78,.7))));
    float glint = pow(max(0., dot(n, normalize(vec3(-.12,.56,1)))), 9.);
    vec3 rgb = base * (.44 + .88 * light + .15 * local.y) + .4 * glint;
    float edge = max(abs(local.x),abs(local.y));
    if (local.z > .474) {
        float d = emblem(id, local.xy);
        float aa = clamp(fwidth(d) * .55, .01, .05);
        rgb *= .42 + .58 * smoothstep(-aa,aa,d);
        rgb += .14 * smoothstep(.16,.37,local.y);
        if (code >= 16)
            rgb = mix(rgb, vec3(1), smoothstep(.3,.37,edge));
    }
    if (code >= 8 && code < 16) {
        rgb = base * (.29 + .67 * smoothstep(.32,.39,edge));
    }
    if (code >= 24)
        rgb = mix(base,vec3(1),.85);
    color = vec4(rgb,1);
}
