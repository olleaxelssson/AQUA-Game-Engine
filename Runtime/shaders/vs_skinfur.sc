$input a_position, a_normal, a_texcoord0, a_tangent, a_color0, a_indices, a_weight, a_texcoord1
$output v_world, v_norm, v_uv, v_tangent, v_tint, v_light
#include <bgfx_shader.sh>
#define FUR 1
#include "skinned.sh"
