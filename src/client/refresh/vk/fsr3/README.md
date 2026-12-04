# AMD FidelityFX SDK 1.1.4: FSR 3 parts (MIT, see LICENSE.txt)

From https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK, tag v1.1.4. Only what FSR 3 needs is kept, in the
SDK's own layout: AMD's FSR 3 wrapper (`src/components/fsr3/`), the FSR 3.1 upscaler, frame interpolation, optical flow, the Vulkan backend (`src/backends/vk/ffx_vk.cpp`),
AMD's frame generation swapchain (`src/backends/vk/FrameInterpolationSwapchain/`), the shader blob tables and the
shared helpers, plus the GPU headers they include (core, FSR 3, FSR 3 upscaler, FSR 1 for RCAS, FSR 2 resources,
frame interpolation, optical flow, SPD).

- `generated/`: the Vulkan shader permutations, made with AMD's `FidelityFX_SC.exe` under Wine by
  `tools/gen_fsr3_shaders.sh` (only needed when the shaders change).
- `ffx_win32_compat.h` (ours): the Windows calls the swapchain uses (critical sections, events, threads, the
  performance counter) on pthreads for Linux; Windows builds use `<windows.h>`. `ffx_linux_compat.h` (ours) is
  force-included too (the `_s` string functions, `_countof`).
- Changes to AMD's files, marked `optech2`:
  - `FrameInterpolationSwapchainVK.h`, `_Helpers.h`: include `ffx_win32_compat.h` in place of `<Windows.h>`.
  - `FrameInterpolationSwapchainVK.cpp`: the full-screen-exclusive structures only on Windows; a void pointer to a
    function pointer by `reinterpret_cast`; two temporaries named (GCC won't bind them to references).
  - `ffx_frameinterpolation.h`: twice the context room outside Windows (`wchar_t` is 4 bytes there).
  - `src/shared/ffx_message.cpp`: includes `ffx_util.h` for `FFX_UNUSED`.
  - `ffx_fsr3upscaler.h`: twice the context room outside Windows too.
  - `src/backends/vk/ffx_vk.cpp`: its scratch arrays laid out on 32-byte steps (`EffectContext` is `alignas(32)` and
    GCC uses aligned SSE stores on it; MSVC does not); falls back to the core `vkGetBufferMemoryRequirements2` (Vulkan 1.1) when the
    KHR name isn't loaded; barriers on a depth+stencil image name the stencil aspect too; its descriptor pool counts
    all six pool sizes (it said 5 and left out the storage buffers).
  - `FrameInterpolationSwapchainVK.cpp`: frees the first set of frame semaphores before making them again (they
    leaked); frees the UI composition objects with the swapchain (they were kept until another device came); waits
    for presents under the lock its present thread holds (its device wait raced that thread).
  - `FrameInterpolationSwapchainVK_UiComposition.cpp`, `_DebugPacing.cpp`: line width 1 (0 is invalid without the
    wide lines feature); no `vkFreeDescriptorSets` on a pool made without the flag for it.
