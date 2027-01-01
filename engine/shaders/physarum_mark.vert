// Each agent of the slime mold is one point, in the cell where it is.

uniform vec2 size;
uniform sampler2D agents;

flat out float moved;

void main()
{
    const int agentsPerRow = 4096;  // must match physarum.cpp
    vec4 agent = texelFetch(agents, ivec2(gl_VertexID % agentsPerRow, gl_VertexID / agentsPerRow), 0);
    moved = agent.w;
    gl_Position = vec4(2.0 * (floor(agent.xy) + 0.5) / size - 1.0, 0.0, 1.0);
}
