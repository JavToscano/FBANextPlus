#version 450
layout(location = 0) in vec2 v_uv;
// The image's row here, counting from its first, after how much the scanlines darken, from 0 to 1.
layout(location = 1) in vec2 v_lines;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_game;

void main()
{
	// Brightest in the middle of each row, and darker between two, as on a cabinet's tube.
	float light = 1.0 - v_lines.x * (0.2 + 0.2 * cos(6.2831853 * v_lines.y));
	o_color = vec4(texture(u_game, v_uv).rgb * light, 1.0);
}
