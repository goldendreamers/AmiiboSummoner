# ImGui NVN Shaders

`imgui_vsh.glsl` and `imgui_fsh.glsl` are the GPL-2.0 GLSL vertex and fragment shader sources corresponding to the precompiled NVN shader binary embedded in `source/imgui_backend/imgui_shader_bin.h`.

- Upstream shader binary and GLSL sources: [Amethyst-szs/smo-lunakit](https://github.com/Amethyst-szs/smo-lunakit) (`imgui.bin` and `LunaKit/ImGuiData/Sources/imgui_{vsh,fsh}.glsl`, GPL-2.0)
- Embedded binary target: NVN GPU code 1.12 (`imgui.bin`, 12,288 bytes, SHA-256 `0a6a57cab2482bfc750fb255e9283c5a2555b66c63d590299753cc7aaf0c12f7`)

## Recompiling the Shader Binary

Nintendo's `glslc` compiler cannot be redistributed. To recompile `imgui_vsh.glsl` and `imgui_fsh.glsl` into an NVN shader binary yourself, use [nvn-shader-compiler](https://github.com/masagrator/nvn-shader-compiler) (together with a `glslc` binary legally extracted from your own game) following the instructions in [Totgocpro/ImGui-nvn](https://github.com/Totgocpro/ImGui-nvn/blob/main/shaders/SHADER_COMPILATION.md).
