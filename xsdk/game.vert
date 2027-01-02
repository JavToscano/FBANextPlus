#version 450
// A corner of the screen's rectangle, in clip space, and where it sits in the game's image.
layout(location = 0) in vec2 a_position;
layout(location = 2) in vec2 a_uv;
layout(location = 3) in vec2 a_lines;
layout(location = 0) out vec2 v_uv;
layout(location = 1) out vec2 v_lines;

void main()
{
	gl_Position = vec4(a_position, 0.0, 1.0);
	v_uv = a_uv;
	v_lines = a_lines;
}
