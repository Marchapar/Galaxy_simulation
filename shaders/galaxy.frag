#version 430
precision mediump float;

in float v_brightness;
in float v_generation;

out vec4 frag_color;

void main()
{
	// Red channel: speed-based brightness (all modes)
	// Green channel: debris generation index (used by post.frag for Debris coloring)
	frag_color = vec4(v_brightness / 5., v_generation / 5., 0., 1.);
}
