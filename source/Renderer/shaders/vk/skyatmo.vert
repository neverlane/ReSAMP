#version 450
#extension GL_GOOGLE_include_directive : require
#include "header.vert"

// the sky polys with the sun's glow, see skyatmo.frag. their vertices carry their colour and the frame's sun: the normal
// the direction to it, u the haze's halo round it and v the low sun's glow on the horizon. what's the same all over is
// worked out here

layout(location = ATTRIB_POS)	in vec3 in_pos;

layout(location = 0) out vec3 v_dir;
layout(location = 1) flat out vec3 v_toSun;
layout(location = 2) flat out vec2 v_strength;
layout(location = 3) out vec4 v_color;
layout(location = 4) out float v_fog;
layout(location = 5) flat out vec3 v_light;
layout(location = 6) flat out vec2 v_toSunAcross;

// the air's thickness at the horizon is 1/HORIZON_AIR of the zenith's
const float HORIZON_AIR = 0.03;
// the air's extinction of the sun's light through the zenith, per colour: the low sun's reddened
const vec3 EXTINCTION = vec3(0.02, 0.05, 0.11);
// how much the light's tinted by the fog's colour, the time cycle's mood
const float TINT = 0.5;

void
main(void)
{
	vec4 Vertex = u_world * vec4(in_pos, 1.0);
	gl_Position = u_proj * u_view * Vertex;
	// the camera's position: the view's rotation (a reflection of x too) is orthonormal
	vec3 camPos = -(transpose(mat3(u_view)) * u_view[3].xyz);
	v_dir = Vertex.xyz - camPos;
	vec3 toSun = normalize(in_normal);
	v_toSun = toSun;
	v_toSunAcross = toSun.xy / max(length(toSun.xy), 1.0e-4);
	v_strength = in_tex0;
	v_color = in_color;
	v_fog = DoFog(gl_Position.w);

	// the sun's light through the air, its brightest colour 1, and the time cycle's tint
	float sunAir = (1.0 + HORIZON_AIR) / (max(toSun.z, 0.0) + HORIZON_AIR);
	vec3 light = exp(-EXTINCTION * sunAir);
	light /= max(max(light.r, light.g), max(light.b, 1.0e-4));
	vec3 fog = u_fogColor.rgb;
	vec3 tint = fog / max(max(fog.r, fog.g), max(fog.b, 1.0e-4));
	v_light = light * mix(vec3(1.0), tint, TINT);
	gl_Position = ToVulkanClip(gl_Position);
}
