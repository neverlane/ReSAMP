// skygfx extended's stochastic sampling (heitz and neyret's): three randomly offset samples blended over a triangle
// grid, so a tiled texture doesn't repeat in squares. It samples with v
// flipped like their TEXCOORD

vec2 StochasticHash(vec2 s)
{
	vec2 x = vec2(dot(s, vec2(127.1, 311.7)), dot(s, vec2(269.5, 183.3)));
	// hlsl's fmod, which keeps the sign
	x -= 3.14159 * trunc(x / 3.14159);
	return fract(sin(x) * 43758.5453);
}

vec4 StochasticSample(sampler2D tex, vec2 uv, vec2 dx, vec2 dy)
{
	return textureGrad(tex, vec2(uv.x, 1.0 - uv.y), vec2(dx.x, -dx.y), vec2(dy.x, -dy.y));
}

// the triangle grid's three offsets of uv and their blend weights
void StochasticGrid(vec2 uv, out vec2 o0, out vec2 o1, out vec2 o2, out vec3 weights)
{
	// uv in the triangle grid's space, scaled by about 2 * sqrt(3)
	vec2 skewUV = uv * 3.464;
	skewUV = vec2(skewUV.x, -0.57735027 * skewUV.x + 1.15470054 * skewUV.y);

	// the triangle's vertices and their blend weights
	vec2 vxID = floor(skewUV);
	vec3 barry = vec3(fract(skewUV), 0.0);
	barry.z = 1.0 - barry.x - barry.y;
	vec2 v0, v1, v2;
	if (barry.z > 0.0) {
		v0 = vxID;
		v1 = vxID + vec2(0.0, 1.0);
		v2 = vxID + vec2(1.0, 0.0);
		weights = barry.zyx;
	} else {
		v0 = vxID + vec2(1.0, 1.0);
		v1 = vxID + vec2(1.0, 0.0);
		v2 = vxID + vec2(0.0, 1.0);
		weights = vec3(-barry.z, 1.0 - barry.y, 1.0 - barry.x);
	}
	o0 = StochasticHash(v0);
	o1 = StochasticHash(v1);
	o2 = StochasticHash(v2);
}

vec4 StochasticTexture(sampler2D tex, vec2 uv)
{
	vec2 o0, o1, o2;
	vec3 weights;
	StochasticGrid(uv, o0, o1, o2, weights);
	// the derivatives of the unshifted uv, or the grid's edges would pick the smallest mip
	vec2 dx = dFdx(uv);
	vec2 dy = dFdy(uv);
	return StochasticSample(tex, uv + o0, dx, dy) * weights.x +
	       StochasticSample(tex, uv + o1, dx, dy) * weights.y +
	       StochasticSample(tex, uv + o2, dx, dy) * weights.z;
}
