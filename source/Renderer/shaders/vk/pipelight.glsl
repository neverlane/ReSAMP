// the cars' and buildings' lighting for pipe.vert, and for pipe.frag on the curved triangles. after pipe.glsl and
// librw's lights.glsl

// adds the light at pos to color (not clamped), returns the specular light's
vec3
PipeLight(inout vec3 color, vec3 pos, vec3 normal)
{
	color += u_ambLight.rgb * surfAmbient;
	color += DoDynamicLight(pos, normal) * surfDiffuse;
	if(u_pipeSpec.x <= 0.0)
		return vec3(0.0);
	// the original's specular light: diffuse 0.25, ambient 0.75, specular 0.65, non-local viewer
	vec3 N = normalize(normal);
	vec3 L = -u_pipeSpecDir.xyz;
	vec3 E = -vec3(u_pipeCamNormal[0][2], u_pipeCamNormal[1][2], u_pipeCamNormal[2][2]);
	color += 0.25 * max(dot(N, L), 0.0) * surfDiffuse;
	color += 0.75 * u_ambLight.rgb * surfAmbient;
	if(dot(N, L) <= 0.0)
		return vec3(0.0);
	float s = max(dot(N, normalize(L + E)), 0.0);
	return vec3(0.65 * u_pipeSpec.x * pow(s, max(u_pipeSpec.y, 1.0)));
}
