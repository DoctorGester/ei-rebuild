SDL3 (https://libsdl.org, https://github.com/libsdl-org/SDL), zlib licence (LICENSE.txt).
SDL 3.4.18 (tag release-3.4.18, commit 829a65d769d935c4852f8159e964312c0957260a) from its source release
SDL3-3.4.18.tar.gz: CMakeLists.txt, cmake/, include/, src/, wayland-protocols/, LICENSE.txt and .git-hash;
its tests, examples, documents and IDE projects left out. Built statically into ei-rebuild.exe (CMakeLists.txt).
Used by the platform layer (src/platform/sdl, src/audio/audio.cpp; docs/notes/platform.md).

Local changes from that release:
- src/video/cocoa/SDL_cocoamouse.m and SDL_cocoawindow.m honor SDL_HINT_MOUSE_RELATIVE_CURSOR_VISIBLE: keep the
  selected cursor visible without warping it to the window centre on capture. The game holds its rotation cursor
  at the right-button press point while reading relative motion.
- src/gpu/metal/SDL_gpu_metal.m: METAL_UploadToTexture reads the source's pixels_per_row / rows_per_layer (it took
  the region's width, so gpu.cpp's 256-byte padded rows went up skewed on Metal; port_gpu's read-back checks), as
  METAL_DownloadFromTexture and the other drivers do. Upstream's fix is commit 32f9c098d5 on main (2026-11-02),
  not in release-3.4.x as of 3.4.20: drop this change once the vendored release includes it.
- src/gpu/d3d12/SDL_gpu_d3d12.c: the hint (so the environment variable) EI_GPU_D3D12_WARP=1 picks the WARP software
  adapter (IDXGIFactory4::EnumWarpAdapter) instead of the high-performance one, in the driver's support check and in
  the device. SDL has no such switch; the Windows CI job (no GPU) and local checks of that path set it
  (docs/notes/harness.md, "The Windows CI job").
- src/gpu/d3d12/SDL_gpu_d3d12.c and include/SDL3/SDL_gpu.h: a lost device (a call answered DXGI_ERROR_DEVICE_REMOVED,
  _HUNG, _RESET or DRIVER_INTERNAL_ERROR) is kept as the device property EI_PROP_GPU_DEVICE_LOST_STRING
  ("EI.gpu.device.lost": the first such error's text with GetDeviceRemovedReason's), a failed Present is reported
  through the same error path, and a uniform buffer that could not be taken (D3D12_INTERNAL_AcquireUniformBufferFromPool
  returns NULL when a removed device refuses its mapping) no longer crashes: D3D12_INTERNAL_PushUniformData drops the
  push and the graphics and compute binds skip the slot, until the submission fails and the renderer ends the game
  (docs/notes/renderer.md, "No device-loss recovery"; scenarios render_device_lost_*). Upstream dereferenced it: a read
  of address 8 after D7's GPU hang, and in D3D12_PushVertexUniformData after WARP removed its device on the Windows CI
  runner (H62f). The renderer reads the property (render::gpu::DeviceLost) for the fatal message's reason.
- src/gpu/d3d12/SDL_gpu_d3d12.c: a draw whose pipeline's descriptors do not all fit into what is left of the command
  buffer's GPU heaps (2048 samplers, 65536 views) gets new heaps first, with every table bound again
  (D3D12_INTERNAL_BindGraphicsResources, D3D12_INTERNAL_GPUDescriptorsFit). Upstream (main as of 2026-12-27 too) took
  new ones only once the heap was exactly full: a draw's samplers were written past its end, a crash in the driver
  where nothing followed (mod_lost_in_astral_cz_ingos), and the tables bound from the old heaps stayed bound. gpu_check's
  "more draws in a submission than a descriptor heap holds" crosses a heap's end; compute, which we do not use, only
  got the count's check.
