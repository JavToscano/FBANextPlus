#version 450
// Scale2x, AdvanceMAME's filter, written from its description at https://www.scale2x.it: each texel is drawn as four,
// and a corner takes the color of the two neighbours beside it when they match, which rounds off steps without making
// up any color.
layout(location = 0) in vec2 v_uv;
// The image's row here, counting from its first, after how much the scanlines darken, from 0 to 1.
layout(location = 1) in vec2 v_lines;
// A texel's size.
layout(location = 2) in vec2 v_texel;
layout(location = 0) out vec4 o_color;
layout(set = 0, binding = 0) uniform sampler2D u_game;

// Colors in 16 bits are at least 1/63 apart.
bool same(vec3 a, vec3 b)
{
	return all(lessThan(abs(a - b), vec3(0.01)));
}

void main()
{
	vec2 at = v_uv / v_texel;
	vec2 centre = (floor(at) + 0.5) * v_texel;
	// Which of the texel's four corners this is: -1 or 1, each way.
	vec2 side = step(0.5, fract(at)) * 2.0 - 1.0;
	vec2 across = vec2(side.x * v_texel.x, 0.0);
	vec2 along = vec2(0.0, side.y * v_texel.y);

	vec3 middle = texture(u_game, centre).rgb;
	// The two neighbours at this corner, and the two across from them.
	vec3 beside = texture(u_game, centre + across).rgb;
	vec3 above = texture(u_game, centre + along).rgb;
	vec3 far_beside = texture(u_game, centre - across).rgb;
	vec3 far_above = texture(u_game, centre - along).rgb;

	bool corner = same(beside, above) && !same(above, far_above) && !same(beside, far_beside);
	vec3 color = corner ? beside : middle;
	// As game.frag's.
	float light = 1.0 - v_lines.x * (0.2 + 0.2 * cos(6.2831853 * v_lines.y));
	o_color = vec4(color * light, 1.0);
}
