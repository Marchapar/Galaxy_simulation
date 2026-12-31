#version 430
precision mediump float;

in vec2 v_texcoord;

out vec4 frag_color;

uniform int u_color_type;
uniform sampler2D u_galaxy;
uniform sampler2D u_blur;

void main()
{
	vec2 galaxy_sample = texture2D(u_galaxy, v_texcoord).rg;
	float stars = galaxy_sample.r;
	float generation = galaxy_sample.g;  // 0=gen0 .. 1=gen5+
	float glow = texture2D(u_blur, v_texcoord).r * 0.2;
	vec3 color_1;
	vec3 color_2;

	if (u_color_type == 0)
	{
		color_1 = vec3(0.05, 0.05, 0.3);
		color_2 = vec3(0.05, 0.3, 0.3);
		frag_color = vec4(0.7 * mix(color_1, color_2 , 0.05 * (stars + glow)) * (stars + glow), 1.);
	}

	else if (u_color_type == 1)
	{
		color_1 = vec3(0.3, 0.05, 0.05);
		color_2 = vec3(0.3, 0.3, 0.05);
		frag_color = vec4(0.7 * mix(color_1, color_2 , 0.1 * (stars + glow)) * (stars + glow), 1.);
	}

	else if (u_color_type == 2)
	{
		color_1 = vec3(0.05, 0.05, 0.3);
		color_2 = vec3(0.3, 0.05, 0.3);
		frag_color = vec4(0.7 * mix(color_1, color_2 , 0.1 * (stars + glow)) * (stars + glow), 1.);
	}

	else
	{
		// Debris mode: grey (gen 0) → orange → red (high generation)
		color_1 = vec3(0.25, 0.25, 0.25);           // original debris: grey-white
		color_2 = vec3(0.4, 0.08, 0.02);             // cascade debris: deep red-orange
		vec3 base_color = mix(color_1, color_2, clamp(generation * 2.5, 0.0, 1.0));
		frag_color = vec4(0.7 * mix(base_color, base_color * 1.5, 0.1 * (stars + glow)) * (stars + glow), 1.);
	}
}
