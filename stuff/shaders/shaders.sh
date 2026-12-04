#!/bin/sh

glslangValidator --variable-name basic_vert_spv -V basic.vert -o ../../src/client/refresh/vk/spirv/basic_vert.c
glslangValidator --variable-name basic_frag_spv -V basic.frag -o ../../src/client/refresh/vk/spirv/basic_frag.c
glslangValidator --variable-name basic_color_quad_vert_spv -V basic_color_quad.vert -o ../../src/client/refresh/vk/spirv/basic_color_quad_vert.c
glslangValidator --variable-name basic_color_quad_frag_spv -V basic_color_quad.frag -o ../../src/client/refresh/vk/spirv/basic_color_quad_frag.c
glslangValidator --variable-name model_vert_spv -V model.vert -o ../../src/client/refresh/vk/spirv/model_vert.c
# optech2: GPU model animation (vk_gpumodel.c)
glslangValidator --variable-name model_gpu_vert_spv -V model_gpu.vert -o ../../src/client/refresh/vk/spirv/model_gpu_vert.c
glslangValidator --variable-name model_frag_spv -V -I. model.frag -o ../../src/client/refresh/vk/spirv/model_frag.c
glslangValidator --variable-name nullmodel_vert_spv -V nullmodel.vert -o ../../src/client/refresh/vk/spirv/nullmodel_vert.c
glslangValidator --variable-name particle_vert_spv -V particle.vert -o ../../src/client/refresh/vk/spirv/particle_vert.c
glslangValidator --variable-name point_particle_vert_spv -V point_particle.vert -o ../../src/client/refresh/vk/spirv/point_particle_vert.c
glslangValidator --variable-name point_particle_frag_spv -V point_particle.frag -o ../../src/client/refresh/vk/spirv/point_particle_frag.c
glslangValidator --variable-name sprite_vert_spv -V sprite.vert -o ../../src/client/refresh/vk/spirv/sprite_vert.c
glslangValidator --variable-name beam_vert_spv -V beam.vert -o ../../src/client/refresh/vk/spirv/beam_vert.c
glslangValidator --variable-name skybox_vert_spv -V skybox.vert -o ../../src/client/refresh/vk/spirv/skybox_vert.c
glslangValidator --variable-name d_light_vert_spv -V d_light.vert -o ../../src/client/refresh/vk/spirv/d_light_vert.c
glslangValidator --variable-name polygon_vert_spv -V polygon.vert -o ../../src/client/refresh/vk/spirv/polygon_vert.c
glslangValidator --variable-name polygon_lmap_vert_spv -V polygon_lmap.vert -o ../../src/client/refresh/vk/spirv/polygon_lmap_vert.c
glslangValidator --variable-name polygon_lmap_frag_spv -V polygon_lmap.frag -o ../../src/client/refresh/vk/spirv/polygon_lmap_frag.c
glslangValidator --variable-name polygon_warp_vert_spv -V polygon_warp.vert -o ../../src/client/refresh/vk/spirv/polygon_warp_vert.c
glslangValidator --variable-name shadows_vert_spv -V shadows.vert -o ../../src/client/refresh/vk/spirv/shadows_vert.c
glslangValidator --variable-name postprocess_vert_spv -V postprocess.vert -o ../../src/client/refresh/vk/spirv/postprocess_vert.c
glslangValidator --variable-name postprocess_frag_spv -V -I. postprocess.frag -o ../../src/client/refresh/vk/spirv/postprocess_frag.c
glslangValidator --variable-name world_warp_vert_spv -V world_warp.vert -o ../../src/client/refresh/vk/spirv/world_warp_vert.c
glslangValidator --variable-name world_warp_frag_spv -V -I. world_warp.frag -o ../../src/client/refresh/vk/spirv/world_warp_frag.c
glslangValidator --variable-name world_warp_ms_frag_spv -V -I. -DMSAA_DEPTH world_warp.frag -o ../../src/client/refresh/vk/spirv/world_warp_ms_frag.c
glslangValidator --variable-name basic_tinted_vert_spv -V basic_tinted.vert -o ../../src/client/refresh/vk/spirv/basic_tinted_vert.c
glslangValidator --variable-name ui_vert_spv -V ui.vert -o ../../src/client/refresh/vk/spirv/ui_vert.c
# optech2: motion vectors from the camera (vk_motion.c)
glslangValidator --variable-name motion_camera_frag_spv -V motion_camera.frag -o ../../src/client/refresh/vk/spirv/motion_camera_frag.c
glslangValidator --variable-name model_motion_vert_spv -V model_motion.vert -o ../../src/client/refresh/vk/spirv/model_motion_vert.c
glslangValidator --variable-name brush_motion_vert_spv -V brush_motion.vert -o ../../src/client/refresh/vk/spirv/brush_motion_vert.c
glslangValidator --variable-name model_motion_frag_spv -V model_motion.frag -o ../../src/client/refresh/vk/spirv/model_motion_frag.c
# optech2: the world depth, one sample per pixel with MSAA (vk_depthresolve.c)
glslangValidator --variable-name depth_resolve_frag_spv -V depth_resolve.frag -o ../../src/client/refresh/vk/spirv/depth_resolve_frag.c
# optech2: TAA (vk_taa.c)
glslangValidator --variable-name taa_frag_spv -V taa.frag -o ../../src/client/refresh/vk/spirv/taa_frag.c
glslangValidator --variable-name smaa_edge_vert_spv -V -I. smaa_edge.vert -o ../../src/client/refresh/vk/spirv/smaa_edge_vert.c
glslangValidator --variable-name smaa_edge_frag_spv -V -I. smaa_edge.frag -o ../../src/client/refresh/vk/spirv/smaa_edge_frag.c
glslangValidator --variable-name smaa_weight_vert_spv -V -I. smaa_weight.vert -o ../../src/client/refresh/vk/spirv/smaa_weight_vert.c
glslangValidator --variable-name smaa_weight_frag_spv -V -I. smaa_weight.frag -o ../../src/client/refresh/vk/spirv/smaa_weight_frag.c
glslangValidator --variable-name smaa_blend_vert_spv -V -I. smaa_blend.vert -o ../../src/client/refresh/vk/spirv/smaa_blend_vert.c
glslangValidator --variable-name smaa_blend_frag_spv -V -I. smaa_blend.frag -o ../../src/client/refresh/vk/spirv/smaa_blend_frag.c
