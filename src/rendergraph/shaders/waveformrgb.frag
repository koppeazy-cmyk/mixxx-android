#version 440

// The fragments of waveformrgb.vert: like rgb.frag, built for the same GLSL
// versions as the vertex shader (they must match to be linked)

layout(location = 0) in highp vec3 vColor;
layout(location = 1) in highp vec2 vBar;
layout(location = 0) out highp vec4 fragColor;

void main() {
    // [AI-GENERATED] Half as bright above the bright bar [AI-GENERATED]
    fragColor = vec4(abs(vBar.x) > vBar.y ? vColor * 0.5 : vColor, 1.0);
}
