#version 450
#extension GL_GOOGLE_include_directive : require
#include "header.frag"

// sky.frag's gradient with the sun's glow added above the horizon: sa's colours and its clouds stay as they are. the
// haze makes a halo round the sun and the low sun a glow along the horizon under it, tinted by the light reddened
// through the air and the time cycle's fog (skyatmo.vert). the glow is smooth all over, no noise

layout(location = 0) in vec3 v_dir;
layout(location = 1) flat in vec3 v_toSun;
layout(location = 2) flat in vec2 v_strength;
layout(location = 3) in vec4 v_color;
layout(location = 4) in float v_fog;
layout(location = 5) flat in vec3 v_light;
layout(location = 6) flat in vec2 v_toSunAcross;

// the haze's halo round the sun: a tight lobe and a broad one, how much of the broad one
const float HALO_TIGHT = 0.85;
const float HALO_BROAD = 0.5;
const float HALO_BROAD_SHARE = 0.35;
// how much more of the halo low down where the haze is, at the horizon, and how high that reaches
const float HALO_LOW = 1.0;
const float HALO_LOW_HEIGHT = 0.3;
// the low sun's glow: how high it reaches, its narrowness round the sun's side is a cube
const float GLOW_HEIGHT = 0.12;
// under the horizon it fades out over this much of the direction's height
const float HORIZON_FADE = 0.05;

// henyey greenstein, 1 towards the sun
float
Phase(float mu, float g)
{
	float r = inversesqrt(1.0 + g*g - 2.0*g*mu);
	return pow(1.0 - g, 3.0) * r*r*r;
}

void
main(void)
{
	// added to the gradient, dithered as sky.frag's
	vec4 color = v_color;
	color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
	float n = fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
	color.rgb = floor(color.rgb*255.0 + n)/255.0;

	// optimisation: none of it under the horizon's fade
	vec3 dir = normalize(v_dir);
	float fade = 1.0 - smoothstep(0.0, HORIZON_FADE, -dir.z);
	vec3 glow = vec3(0.0);
	if(fade > 0.0){
		float h = max(dir.z, 0.0);

		// the haze's halo, more of it low down
		if(v_strength.x > 0.0){
			float mu = dot(dir, v_toSun);
			float halo = mix(Phase(mu, HALO_TIGHT), Phase(mu, HALO_BROAD), HALO_BROAD_SHARE);
			glow = v_light * (v_strength.x * halo * (1.0 + HALO_LOW * exp(-h / HALO_LOW_HEIGHT)));
		}

		// the low sun's glow along the horizon on its side, from under it too as it sets. none with the sun high
		if(v_strength.y > 0.0){
			vec2 across = dir.xy * inversesqrt(max(dot(dir.xy, dir.xy), 1.0e-8));
			float side = max(0.5 + 0.5*dot(across, v_toSunAcross), 0.0);
			glow += v_light * (v_strength.y * side*side*side * exp(-h / GLOW_HEIGHT));
		}
		glow *= fade;
	}
	fragColor = vec4(color.rgb + glow, color.a);
}
