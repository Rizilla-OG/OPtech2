# AMD FidelityFX FSR 2.2.1 (MIT, see LICENSE.txt)

From https://github.com/GPUOpen-Effects/FidelityFX-FSR2, tag v2.2.1 (commit 1680d1e). Only the API, the
Vulkan backend and the GLSL shaders are kept; OpenTech2's side is `../vk_fsr2.c` and `../vk_fsr2_glue.cpp`.

- `generated/`: the Vulkan shader permutations, made with AMD's `FidelityFX_SC.exe` under Wine by
  `tools/gen_fsr2_shaders.sh` (only needed when the shaders change).
- `ffx_linux_compat.h` (ours): force-included so the Windows-only code builds with GCC/Clang and MinGW.
- Changes to AMD's files, marked `optech2`:
  - `vk/ffx_fsr2_vk.cpp`: barriers use `VK_QUEUE_FAMILY_IGNORED` (was 0, wrong for images shared between
    queue families); depth formats with stencil get the stencil aspect too.
  - `ffx_types.h`: `FfxResource.hasStencil` for that.
