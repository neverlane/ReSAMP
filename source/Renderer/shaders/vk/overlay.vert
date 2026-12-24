#version 450
// the cached overlay put over the frame (ImGuiMenu.cpp): one triangle over the screen
void
main(void)
{
	vec2 p = vec2((gl_VertexIndex << 1) & 2, gl_VertexIndex & 2);
	gl_Position = vec4(p*2.0 - 1.0, 0.0, 1.0);
}
