#version 450
layout(location = 0) in vec2 point;
layout(location = 1) flat in vec4 state;
layout(location = 0) out vec4 color;

const vec3 mint = vec3(.24,1,.81);
const vec3 ice = vec3(.35,.81,1);
const vec3 gold = vec3(1,.71,.22);

// Five-column arcade lettering, top bit first.
const int glyph[40] = int[](
    127,48,24,48,127, 126,1,1,1,126, 64,64,127,64,64, 63,72,72,72,63,
    64,64,127,64,64, 127,72,76,74,49, 65,65,127,65,65, 49,73,73,73,70
);
float word(vec2 p) {
    p.x -= .155 * p.y;
    vec2 uv = p * vec2(21,18) + vec2(23.5,3.5);
    ivec2 cell = ivec2(floor(uv));
    if (cell.x < 0 || cell.x >= 47 || cell.y < 0 || cell.y >= 7 || cell.x % 6 == 5)
        return 0.;
    return float((glyph[cell.x/6*5 + cell.x%6] >> cell.y) & 1);
}

vec3 backdrop(vec2 p) {
    float t = state.x;
    vec3 rgb = vec3(.028,.048,.108) + vec3(.016,.045,.08) * (1.-smoothstep(.15,1.9,length(p)));
    if (state.z < .5) {
        // Downrange lights travel along the floor toward the player.
        float z = 1. / max(.15, .39 - p.y);
        vec2 track = vec2(p.x*z*2.6,z*2.-t*.48);
        vec2 line = abs(fract(track-.5)-.5) / max(fwidth(track),vec2(.0001));
        float rails = 1. - smoothstep(.3,1.3,min(line.x,line.y));
        rgb += ice * rails * .18 * (1.-smoothstep(-.9,.1,p.y));
        rgb += vec3(.095,.055,.16) * exp(-9.*abs(p.y-.095));
    } else if (state.z < 1.5) {
        // Slow range rings with short illuminated tick marks.
        float r = length(p);
        float sweep = fract(3. * r - t * .24);
        float ticks = step(.84,fract(atan(p.y,p.x)*21.645));
        rgb += mint * (.08 * pow(sweep,6.) + .14 * ticks * step(.955,sweep));
    }
    if (state.z < 1.5) {
        vec2 grid = p*vec2(12.,10.);
        float rnd = fract(sin(dot(floor(grid),vec2(17.13,41.71)))*1587.);
        rgb += ice * smoothstep(.93,1.,rnd) * (1.-smoothstep(.01,.058,length(fract(grid)-.5)));
        rgb += mint * state.w * .16 * exp(-6.*abs(length(p)-2.3+state.w*2.));
    }
    if (state.y == -1.) {
        vec2 q = p - vec2(0,.54);
        rgb += vec3(.01,.09,.16) * exp(-4.*abs(q.y));
        rgb = mix(rgb,vec3(.075,.3,.56),word(q + vec2(.013,.045)));
        rgb = mix(rgb,mix(ice, vec3(.97,1.,1.),smoothstep(-.21,.1,q.y)),word(q));
    }
    return rgb;
}

vec3 well(vec2 p) {
    vec2 a = abs(p);
    bool centre = a.x <= 7.;
    float rim = min(max(a.x-7.,a.y-13.),max(a.x-22.,a.y-7.));
    if (rim > .24) discard;
    int side = centre ? (p.y > 0. ? 0 : 2) : (p.x > 0. ? 1 : 3);
    bool activeWell = side == int(state.y);
    vec3 accent = activeWell ? mint : vec3(.22,.36,.55);
    vec2 grid = abs(fract(p)-.5);
    float line = smoothstep(.452,.5,max(grid.x,grid.y));
    vec3 rgb = vec3(.034,.065,.122) + line * .046;
    float lane = centre ? p.x : -p.y;
    float depth = centre ? a.y : a.x-7.;
    if (activeWell) {
        rgb += vec3(.012,.047,.052);
        rgb += mint * .095 * (1.-smoothstep(.42,.5,abs(lane + 6.5-state.z)));
        // A moving chevron on either edge points inward.
        float arrow = abs(fract((depth-.65*abs(fract(lane)-.5))*.42 + state.x*.52)-.5);
        if (abs(lane) > 6.64) rgb += mint * .52 * (1.-smoothstep(.04,.09,arrow));
    }
    rgb += accent * (.17 + .1*state.w) * exp(3.*min(rim,0.));
    if (rim > .0) rgb = accent * (1.-smoothstep(.1,.26,rim));
    if (depth < .055) rgb = gold*.81;
    return rgb;
}

void main() {
    color = vec4(state.y < 0. ? backdrop(point) : well(point),1.);
}
