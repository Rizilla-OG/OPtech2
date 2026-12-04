# AMD FidelityFX SDK 1.1.4: FSR 3 frame generation parts (MIT, see LICENSE.txt)

From https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK, tag v1.1.4. Only what frame generation needs is
kept, in the SDK's own layout: frame interpolation, optical flow, the Vulkan backend (`src/backends/vk/ffx_vk.cpp`),
AMD's frame generation swapchain (`src/backends/vk/FrameInterpolationSwapchain/`), the shader blob tables and the
shared helpers, plus the GPU headers they include (core, frame interpolation, optical flow, SPD).

- `generated/`: the Vulkan shader permutations, made with AMD's `FidelityFX_SC.exe` under Wine by
  `tools/gen_fsr3_shaders.sh` (only needed when the shaders change).
- `ffx_win32_compat.h` (ours): the Windows calls the swapchain uses (critical sections, events, threads, the
  performance counter) on pthreads for Linux; Windows builds use `<windows.h>`. `../fsr2/ffx_linux_compat.h` is
  force-included too (the `_s` string functions, `_countof`).
- Changes to AMD's files, marked `optech2`:
  - `FrameInterpolationSwapchainVK.h`, `_Helpers.h`: include `ffx_win32_compat.h` in place of `<Windows.h>`.
  - `FrameInterpolationSwapchainVK.cpp`: the full-screen-exclusive structures only on Windows; a void pointer to a
    function pointer by `reinterpret_cast`; two temporaries named (GCC won't bind them to references).
  - `ffx_frameinterpolation.h`: twice the context room outside Windows (`wchar_t` is 4 bytes there).
  - `src/shared/ffx_message.cpp`: includes `ffx_util.h` for `FFX_UNUSED`.
