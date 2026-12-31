// Covers the whole window, for everything that is drawn pixel by pixel.

out vec2 screen;  // (0, 0) bottom left to (1, 1) top right

void main()
{
    // One triangle big enough to cover the whole window; no vertex data needed.
    screen = vec2((gl_VertexID << 1) & 2, gl_VertexID & 2);
    gl_Position = vec4(screen * 2.0 - 1.0, 0.0, 1.0);
}
