#version 450
layout(location = 0) in vec3 position;
layout(binding = 1) uniform Camera {
    mat4 model;
    mat4 view;
    mat4 proj;
    vec4 fx;
} camera;
layout(location = 0) out vec2 point;
layout(location = 1) flat out vec4 state;

void main() {
    state = camera.fx;
    if (state.y < 0.) {
        float aspect = abs(camera.proj[1][1] / camera.proj[0][0]);
        point = position.xy * vec2(aspect,1);
        point /= min(1., aspect / 1.77778);
        gl_Position = vec4(position.x,position.y * sign(camera.proj[1][1]),.99999,1);
    } else {
        point = position.xy * vec2(22.4,13.4);
        // Keep the backing plane behind the cubes on either side of the grid.
        float face = camera.model[3].z;
        vec3 world = mat3(camera.model) * vec3(point, -.51 * face);
        gl_Position = camera.proj * camera.view * vec4(world, 1);
    }
}
