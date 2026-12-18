#include "window.hpp"

#include <SDL3/SDL.h>
#if defined(__APPLE__)
#include <SDL3/SDL_metal.h>
#endif

namespace viewer {

Window::Window(const char* title, int width, int height) {
  if (!SDL_Init(SDL_INIT_VIDEO)) {
    return;
  }
  SDL_WindowFlags flags = SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
#if defined(__APPLE__)
  flags |= SDL_WINDOW_METAL;
#endif
  window_ = SDL_CreateWindow(title, width, height, flags);
  if (window_ == nullptr) {
    return;
  }
#if defined(__APPLE__)
  metal_view_ = SDL_Metal_CreateView(window_);
  surface_ = metal_view_ != nullptr ? SDL_Metal_GetLayer(metal_view_) : nullptr;
#elif defined(_WIN32)
  surface_ = SDL_GetPointerProperty(SDL_GetWindowProperties(window_),
                                    SDL_PROP_WINDOW_WIN32_HWND_POINTER,
                                    nullptr);
#endif
  if (surface_ == nullptr) {
    SDL_DestroyWindow(window_);
    window_ = nullptr;
  }
}

Window::~Window() {
#if defined(__APPLE__)
  if (metal_view_ != nullptr) {
    SDL_Metal_DestroyView(metal_view_);
  }
#endif
  if (window_ != nullptr) {
    SDL_DestroyWindow(window_);
  }
  SDL_Quit();
}

void Window::PixelSize(int* width, int* height) const {
  SDL_GetWindowSizeInPixels(window_, width, height);
}

std::int64_t SdlClock::NowNanos() const {
  return static_cast<std::int64_t>(SDL_GetTicksNS());
}

}  // namespace viewer
