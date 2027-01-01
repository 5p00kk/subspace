// See physarum_mark.vert. These are added up.

flat in float moved;

out vec4 marks;

void main()
{
    marks = vec4(1.0, moved, 0.0, 0.0) / 255.0;
}
