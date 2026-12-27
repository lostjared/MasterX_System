#version 450

layout(location = 0) in vec2 out_uv;
layout(location = 0) out vec4 out_color;

layout(binding = 0) uniform sampler2D sprite_tex;

layout(push_constant) uniform SpritePushConstants {
    float screenWidth;
    float screenHeight;
    float spritePosX;
    float spritePosY;
    float spriteSizeW;
    float spriteSizeH;
    float effectsOn;
    float padding2;
    vec4 params;
} pc;

// Atlas of the 55 half-width katakana rendered by the MXVK rain sample.
// Each column has its own phase, speed and tail length on a 1280x720 grid.
float randomColumn(float n) {
    return fract(sin(n * 23.947) * 4583.271);
}

void main() {
    vec2 cell = out_uv * vec2(1280.0, 720.0) / vec2(16.0, 34.0);
    float column = floor(cell.x);
    float speed = mix(9.0, 26.0, randomColumn(column + 82.0));
    float count = min(22.0, floor(12.0 + 27.0 * randomColumn(column + 162.0)));
    float start = 33.0 * randomColumn(column + 242.0);
    float head = mod(pc.params.x * speed, 25.0 + count + start) - start;
    float tail = floor(head) - floor(cell.y);
    if (tail < 0.0 || tail > count) discard;
    float glyph = mod(floor(start * 13.0) + floor(cell.y) * 17.0 + column * 11.0
                      + floor(pc.params.x * 20.0) + tail * 5.0, 55.0);
    vec2 pixel = fract(cell) * vec2(16.0, 34.0) - vec2(0.0, 1.0);
    if (pixel.y < 0.0 || pixel.y >= 32.0) discard;
    vec2 atlasSize = vec2(128.0, 224.0);
    vec2 uv = (vec2(mod(glyph, 8.0), floor(glyph / 8.0)) * vec2(16.0, 32.0) + pixel) / atlasSize;
    float glow = texture(sprite_tex, uv + vec2(1.0, 0.0) / atlasSize).r
               + texture(sprite_tex, uv - vec2(1.0, 0.0) / atlasSize).r
               + texture(sprite_tex, uv - vec2(0.0, 1.0) / atlasSize).r;
    float alpha = texture(sprite_tex, uv).r + glow * (tail == 0.0 ? 0.43 : tail <= 2.0 ? 0.28 : 0.13);
    float red = tail <= 2.0 ? 1.0 : max(0.14, 1.0 - tail / count);
    out_color = vec4(red, 0.0, 0.0, min(1.0, alpha) * pc.params.w);
}
