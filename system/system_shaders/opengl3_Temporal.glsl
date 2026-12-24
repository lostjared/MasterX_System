#version 130
varying vec2 vUV;
// Adapted from the OpenGL GLSL Shader Collection (MIT), Copyright (c) 2026 Jared Bruni.
uniform sampler2D uTex;
uniform float uTime;
uniform vec2 uResolution;

void main(void) {
    // --- 1. Parameter Setup (Simulating FilterParams) ---
    // Controls the height of the horizontal bands
    int square_size = 64; 
    
    // Simulate the buffer size
    int numFrames = 30;   
    
    // Simulate start_index moving over time
    int start_index = int(uTime * 20.0); 
    int start_dir = 1;

    // --- 2. C++ Logic Translation ---
    
    // Convert normalized UV (0.0-1.0) to Pixel Y (0-Height)
    int y = int(vUV.y * uResolution.y);
    
    int block_row = y / square_size;
    
    // period = 2 * (params.numFrames - 1);
    int period = 2 * (numFrames - 1);
    if (period <= 0) {
        period = 1;
    }
    
    // int start_pos = ...
    int start_pos = (start_dir == 1) ? start_index : (2 * (numFrames - 1)) - start_index;
    
    // int pos = (start_pos + block_row) % period;
    // Note: GLSL mod can be negative for negative inputs, so we ensure positivity
    int pos = (start_pos + block_row) % period;
    if (pos < 0) pos += period; // Safety for negative modulo results
    
    // int frame_index = ...
    int frame_index = (pos < numFrames) ? pos : period - pos;
    
    // Clamping checks
    if (frame_index < 0) frame_index = 0;
    if (frame_index >= numFrames) frame_index = numFrames - 1;

    // --- 3. Sampling & Blending ---

    // Sample Current Frame
    vec4 currentFrame = texture2D(uTex, vUV);
    
    // Simulate History Frame:
    // Since we don't have previous textures, we simulate "past time" 
    // by offsetting the X coordinate based on the calculated frame_index.
    // This creates the "shifting bands" look.
    float timeDisplacement = float(frame_index) * 0.005; // 0.005 is the offset strength
    vec2 historyUV = vUV;
    historyUV.x += timeDisplacement; 
    
    // Wrap UVs if they go off screen
    if(historyUV.x > 1.0) historyUV.x -= 1.0;
    
    vec4 historyFrame = texture2D(uTex, historyUV);

    // Blend: 50% Current + 50% History
    gl_FragColor = (currentFrame * 0.5) + (historyFrame * 0.5);
    
    // Ensure alpha is solid
    gl_FragColor.a = 1.0;
}