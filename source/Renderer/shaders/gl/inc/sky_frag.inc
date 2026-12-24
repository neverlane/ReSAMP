static const char* sky_frag_src =
"FSIN vec4 v_color;\n"
"FSIN vec2 v_tex0;\n"
"FSIN float v_fog;\n"
"void main(void)\n"
"{\n"
"    vec4 color = v_color;\n"
"    color.rgb = mix(u_fogColor.rgb, color.rgb, v_fog);\n"
"    // rounds up to the next 8-bit level as often as the colour is past the lower one, with a noise threshold per pixel\n"
"    float n = fract(52.9829189*fract(dot(gl_FragCoord.xy, vec2(0.06711056, 0.00583715))));\n"
"    color.rgb = floor(color.rgb*255.0 + n)/255.0;\n"
"    FRAGCOLOR(color);\n"
"}\n"
;
