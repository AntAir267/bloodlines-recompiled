; Ambient occlusion (port/ao.c): the screen quad of its passes. Positions already in clip space, half a
; pixel up and left; texture coordinates 0..1 over the target.
vs_2_0
dcl_position v0
dcl_texcoord v1
mov oPos, v0
mov oT0.xy, v1
