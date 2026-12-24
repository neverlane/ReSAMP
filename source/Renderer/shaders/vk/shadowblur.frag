#version 450
#extension GL_GOOGLE_include_directive : require
#include "header.frag"

layout(location = 0) in vec4 v_color;
layout(location = 1) in vec2 v_tex0;
layout(location = 2) in float v_fog;

// a realtime shadow's raster at half its size, what CShadowCamera's inversion, resample, four blur passes and gradient
// did in eleven: the source's 2x2 boxes (linearly filtered between its texels) under the binomial the four [1 2 1]
// passes each way make, inverted, times the gradient (tex1). opaque, as d3d's camera rasters had no alpha: the shadows'
// alpha test keeps all of it. the black border CShadows drew round it after, so it doesn't run on past the edge
void
main(void)
{
	ivec2 p = ivec2(gl_FragCoord.xy);
	ivec2 size = textureSize(tex0, 0)/2;
	if(any(equal(p, ivec2(0))) || any(equal(p, size - 1))){
		fragColor = vec4(0.0, 0.0, 0.0, 1.0);
		return;
	}
	const float w[9] = float[](1.0, 8.0, 28.0, 56.0, 70.0, 56.0, 28.0, 8.0, 1.0);
	vec2 step = 2.0/vec2(textureSize(tex0, 0));
	vec4 sum = vec4(0.0);
	for(int j = 0; j < 9; j++){
		vec4 row = vec4(0.0);
		for(int i = 0; i < 9; i++)
			row += w[i]*texture(tex0, TEXCOORD(v_tex0 + vec2(i - 4, j - 4)*step));
		sum += w[j]*row;
	}
	fragColor = vec4((1.0 - sum.rgb/65536.0)*texture(tex1, TEXCOORD(v_tex0)).rgb, 1.0);
}
