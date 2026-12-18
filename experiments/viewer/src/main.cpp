// cmr_viewer: SDL3 + bgfx + GLM + Dear ImGui over original synthetic data.
// Controls: drag the sliders in the "Loop and camera" panel; Esc quits.
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string_view>

#include <SDL3/SDL.h>
#include <bgfx/bgfx.h>
#include <imgui.h>
#include <backends/imgui_impl_sdl3.h>

#include "cmr/fixed_step.hpp"
#include "imgui_bgfx.hpp"
#include "panels.hpp"
#include "scene.hpp"
#include "window.hpp"

namespace {

constexpr bgfx::ViewId kSceneView = 0;
constexpr bgfx::ViewId kUiView = 255;
constexpr std::int64_t kStepNanos = 1'000'000'000 / 60;

// Initializes bgfx for `window`. Returns false on failure.
bool InitBgfx(const viewer::Window& window, std::uint32_t reset) {
  int w = 0;
  int h = 0;
  window.PixelSize(&w, &h);
  bgfx::renderFrame();  // Single-threaded mode: no separate render thread.
  bgfx::Init init;
  init.type = bgfx::RendererType::Count;  // Pick the best for the platform.
  init.swapChain.nwh = window.NativeSurface();
  init.swapChain.width = static_cast<std::uint32_t>(w);
  init.swapChain.height = static_cast<std::uint32_t>(h);
  init.reset = reset;
  return bgfx::init(init);
}

}  // namespace

// Runs the viewer. `--frames N` exits after N frames (smoke testing).
int main(int argc, char** argv) {
  int max_frames = -1;
  for (int i = 1; i + 1 < argc; ++i) {
    if (std::string_view(argv[i]) == "--frames") max_frames = std::atoi(argv[i + 1]);
  }

  viewer::Window window("cmr viewer (synthetic data)", 1100, 720);
  if (!window.ok()) {
    std::fprintf(stderr, "window creation failed: %s\n", SDL_GetError());
    return 1;
  }
  constexpr std::uint32_t kReset = BGFX_RESET_VSYNC;
  if (!InitBgfx(window, kReset)) {
    std::fprintf(stderr, "bgfx init failed\n");
    return 1;
  }
  std::printf("renderer: %s\n",
              bgfx::getRendererName(bgfx::getRendererType()));

  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGui::GetIO().IniFilename = nullptr;  // Do not write imgui.ini.
  ImGui_ImplSDL3_InitForOther(window.sdl());
  int exit_code = 0;
  {
    viewer::ImGuiBgfx ui_renderer(kUiView);
    viewer::Scene scene;
    viewer::Panels panels;
    viewer::Camera camera;
    viewer::SdlClock clock;
    cmr::FixedStepper stepper(clock, kStepNanos);
    if (!scene.ok() || !ui_renderer.ok()) {
      std::fprintf(stderr, "shader load failed (see CMR_SHADER_DIR)\n");
      exit_code = 1;
    }

    bgfx::setViewClear(kSceneView, BGFX_CLEAR_COLOR | BGFX_CLEAR_DEPTH,
                       0x20242cff, 1.0f, 0);
    int last_w = 0;
    int last_h = 0;
    window.PixelSize(&last_w, &last_h);
    bool running = exit_code == 0;
    for (int frame = 0; running && frame != max_frames; ++frame) {
      SDL_Event event;
      while (SDL_PollEvent(&event)) {
        ImGui_ImplSDL3_ProcessEvent(&event);
        if (event.type == SDL_EVENT_QUIT ||
            (event.type == SDL_EVENT_KEY_DOWN &&
             event.key.key == SDLK_ESCAPE)) {
          running = false;
        }
      }
      int w = 0;
      int h = 0;
      window.PixelSize(&w, &h);
      if (w != last_w || h != last_h) {
        bgfx::SwapChain resized;  // Other fields keep their current values.
        resized.width = static_cast<std::uint32_t>(w);
        resized.height = static_cast<std::uint32_t>(h);
        bgfx::reset(kReset, &resized);
        last_w = w;
        last_h = h;
      }

      const cmr::StepResult step = stepper.Advance();
      for (int i = 0; i < step.updates; ++i) {
        scene.Update(1.0f / 60.0f);
      }

      ImGui_ImplSDL3_NewFrame();
      ImGui::NewFrame();
      viewer::LoopStats stats;
      stats.updates_this_frame = step.updates;
      stats.alpha = step.alpha;
      stats.fps = ImGui::GetIO().Framerate;
      panels.Draw(&camera, stats);
      ImGui::Render();

      bgfx::setViewRect(kSceneView, 0, 0, static_cast<std::uint16_t>(w),
                        static_cast<std::uint16_t>(h));
      bgfx::touch(kSceneView);
      scene.Draw(kSceneView, camera, w, h);
      ui_renderer.Render(ImGui::GetDrawData());
      bgfx::frame();
    }
  }
  ImGui_ImplSDL3_Shutdown();
  ImGui::DestroyContext();
  bgfx::shutdown();
  return exit_code;
}
