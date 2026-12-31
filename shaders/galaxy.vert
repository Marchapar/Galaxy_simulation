#version 430
precision mediump float;

in vec4 a_position;
in vec4 a_speed;

out float v_brightness;
out float v_generation;

uniform mat4 u_mvp;

void main()
{
	v_brightness = length(vec3(a_speed));
	v_generation = a_speed.w;  // debris generation encoded in w component
	gl_Position = u_mvp * vec4(a_position.xyz, 1.);
}
