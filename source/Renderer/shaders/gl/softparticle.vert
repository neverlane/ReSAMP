// librw's im3d.vert for the soft particles, see softparticle.frag
VSIN(ATTRIB_POS) vec3 in_pos;
VSOUT vec4 v_color;
VSOUT vec2 v_tex0;
VSOUT float v_fog;
VSOUT vec3 v_clip; // clip space x, y and w
VSOUT vec3 v_view; // relative to the camera, z ahead
VSOUT float v_softDepth;
VSOUT vec2 v_depthToView; // the projection's z row, from the depth back to the view's z
void main(void)
{
    vec4 Vertex = u_world * vec4(in_pos, 1.0);
    vec4 View = u_view * Vertex;
    gl_Position = u_proj * View;
    v_color = in_color;
    v_tex0 = in_tex0;
    v_fog = DoFog(gl_Position.w);
    v_clip = gl_Position.xyw;
    v_view = View.xyz;
    // the vertices' normal x: how deep it fades in, 0 for not at all
    v_softDepth = in_normal.x;
    v_depthToView = vec2(u_proj[2][2], u_proj[3][2]);
}
