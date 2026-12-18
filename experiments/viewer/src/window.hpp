// Window and native-handle abstraction. All platform-specific code (Cocoa
// Metal layer, Win32 HWND) lives in window.cpp; the rest of the viewer only
// sees this interface.
#ifndef CMR_VIEWER_WINDOW_HPP_
#define CMR_VIEWER_WINDOW_HPP_

#include <cstdint>

#include "cmr/fixed_step.hpp"

struct SDL_Window;

namespace viewer {

// RAII owner of the SDL library, one window, and the platform surface.
class Window {
 public:
  Window(const char* title, int width, int height);
  ~Window();
  Window(const Window&) = delete;
  Window& operator=(const Window&) = delete;

  bool ok() const { return window_ != nullptr; }
  SDL_Window* sdl() const { return window_; }

  // Native surface pointer suitable for bgfx::PlatformData::nwh.
  void* NativeSurface() const { return surface_; }

  // Size in pixels (not points) for swap-chain sizing.
  void PixelSize(int* width, int* height) const;

 private:
  SDL_Window* window_ = nullptr;
  void* metal_view_ = nullptr;  // SDL_MetalView on Apple platforms.
  void* surface_ = nullptr;
};

// Monotonic clock backed by SDL's performance counter.
class SdlClock : public cmr::Clock {
 public:
  std::int64_t NowNanos() const override;
};

}  // namespace viewer

#endif  // CMR_VIEWER_WINDOW_HPP_
