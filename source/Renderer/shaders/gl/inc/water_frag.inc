static const char* water_frag_src =
"uniform sampler2D tex0;\n"
"FSIN vec4 v_color;\n"
"FSIN vec2 v_tex0;\n"
"FSIN float v_fog;\n"
"void main(void)\n"
"{\n"
"    // the water's stochastic sampling, 1.2 times as dense as skygfx extended's\n"
"    vec4 color = v_color * StochasticTexture(tex0, v_tex0 * 1.2);\n"
"    color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);\n"
"    DoAlphaTest(color.a);\n"
"    FRAGCOLOR(color);\n"
"}\n"
;
