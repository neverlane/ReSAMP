#version 450
#extension GL_GOOGLE_include_directive : require
#include "header.frag"

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_tex0;
layout(location = 2) in float v_fog;

// the sky gradient: rounds up to the next 8-bit level as often as the colour is past the lower one, with an
// interleaved gradient noise threshold per pixel, so close colours don't band
void
main(void)
{
	vec4 color = v_color;
	color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);
	float n = fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));
	color.rgb = floor(color.rgb*255.0 + n)/255.0;
	fragColor = color;
}
