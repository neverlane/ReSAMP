// the user block of the custom pipelines, in CustomPipeRegisterUniforms' order
#define USER_UNIFORMS \
	vec4 u_pipeEnv; \
	vec4 u_pipeEnvFactor; \
	vec4 u_pipeEnvXform; \
	vec4 u_pipeSpec; \
	vec4 u_pipeSpecDir; \
	mat4 u_pipeCamNormal; \
	vec4 u_pipeWind; \
	mat4 u_pipeSsrViewProj; \
	vec4 u_pipeSsrCamPos; \
	vec4 u_pipeSkyTop; \
	vec4 u_pipeSkyBottom; \
	vec4 u_pipeRtFade;
