/* Adapted for MasterX from MXVK shaders/F/Fractal1.glsl. */
#ifdef GL_ES
precision mediump float;
#endif

varying vec2 vUV;


uniform float uTime;
uniform sampler2D uTex;
uniform vec2 uResolution;

void main(void)
{
    // Convert normalized coordinates [0,1] to [-1,1] space
    vec2 uv = (vUV * 2.0) - 1.0;

    // Dynamic zooming to ensure the fractal remains visible
    float zoom = pow(0.8, uTime * 0.5);  // Slower exponential zoom
    uv *= zoom;

    // Adjust center dynamically based on zoom level to keep fractal visible
    vec2 center = vec2(-0.75, 0.0);  // Initial center of the Mandelbrot set
    center += vec2(-0.3, -0.4) * (1.0 - zoom);  // Adjust position over zoom
    
    vec2 z = vec2(0.0);
    vec2 c = uv + center;  // Shift UV to the current center

    const int MAX_ITER = 400;  
    int i;

    for(i = 0; i < MAX_ITER; i++)
    {
        z = vec2(z.x * z.x - z.y * z.y + c.x,
                 2.0 * z.x * z.y + c.y);
        if(dot(z, z) > 4.0)
            break;
    }

    float normalized = float(i) / float(MAX_ITER);
    vec3 rainbow = 0.5 + 0.5 * cos(6.28318 * (vec3(0.5, 0.3, 0.1) + normalized * 3.0));
    vec3 texColor = texture2D(uTex, vUV).rgb;
    gl_FragColor= vec4(mix(texColor, rainbow, 0.8), 1.0);
}
