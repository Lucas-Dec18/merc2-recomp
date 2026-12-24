// merc2 - ReXGlue Recompiled Project

#include <memory>

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

#include <rex/app/title_app.h>
#include <rex/filesystem/file_system.h>
#include <rex/filesystem/mount.h>
#include <rex/kernel/title_runtime.h>
#include <rex/hid/input_system.h>
#include <rex/input_keys.h>
#include <rex/setting.h>
#include <rex/ui/ui_event.h>
#include <rex/ui/ui_system.h>
#include <rex/utility.h>

#include "generated/default/merc2_init.h"
#include "merc2_mouse.h"

namespace {

// F11 alterna janela/tela cheia (o jogo sempre abre em janela).
// F1 captura/solta o mouse (camera pelo mouse, ver merc2_mouse.cpp); F5/F6 sensibilidade horizontal -/+,
// F7/F8 vertical -/+ (salvas em mouse_config.txt). Movimento e botoes do mouse vao para merc2::mouse.
class HostKeys final : public rex::ui::IUIEventListener {
 public:
  HostKeys(rex::ui::IUISystem& ui, rex::hid::IInputSystem& input) : ui_(ui), input_(input) {}

  void OnUIEvent(const rex::ui::UIEvent&) override {}

  void OnInputEvent(rex::InputEvent& event) override {
    using T = rex::InputEvent::Type;
    switch (event.type) {
      case T::kMotion:
        merc2::mouse::Feed(event.dx, event.dy);
        return;
      case T::kButtonDown:
      case T::kButtonUp:
        if (merc2::mouse::Captured() && event.button <= rex::MouseButton::kMiddle) {
          merc2::mouse::SetButton(static_cast<int>(event.button), event.type == T::kButtonDown);
          event.handled = true;
        }
        return;
      case T::kFocusLost:
        if (merc2::mouse::Captured()) SetCapture(false);
        return;
      case T::kKeyDown:
        break;
      default:
        return;
    }
    if (event.repeat) return;
    switch (event.key) {
      case rex::VirtualKey::kF11: {
        auto& fullscreen = ui_.GetSettings().fullscreen;
        (void)fullscreen.Set(rex::SettingLayer::kRuntime, !fullscreen.Get());
        break;
      }
      case rex::VirtualKey::kF1: SetCapture(!merc2::mouse::Captured()); break;
      case rex::VirtualKey::kF5: merc2::mouse::AdjustSensitivity(0, -5); break;
      case rex::VirtualKey::kF6: merc2::mouse::AdjustSensitivity(0, +5); break;
      case rex::VirtualKey::kF7: merc2::mouse::AdjustSensitivity(1, -5); break;
      case rex::VirtualKey::kF8: merc2::mouse::AdjustSensitivity(1, +5); break;
      default: return;
    }
    event.handled = true;
  }

 private:
  void SetCapture(bool on) {
    // mnk_mouse liga o pointer lock relativo do SDK (contagens cruas, sem aceleracao do Windows).
    (void)input_.GetSettings().mnk_mouse.Set(rex::SettingLayer::kRuntime, on);
    merc2::mouse::SetCaptured(on);
  }

  rex::ui::IUISystem& ui_;
  rex::hid::IInputSystem& input_;
};

}  // namespace

class Merc2App : public rex::app::TitleApp {
 public:
  Merc2App() : TitleApp("merc2", GetRecompiledModule()) {}

 protected:
  rex::Result<void> OnInit() override {
    (void)GetUI().GetSettings().fullscreen.Set(rex::SettingLayer::kTitle, false);
    auto result = TitleApp::OnInit();
    if (!result) {
      return result;
    }
    host_keys_ = std::make_unique<HostKeys>(GetUI(), GetInput());
    host_keys_guard_ = GetUI().AddEventListener(*host_keys_);
    return result;
  }

 private:
  std::unique_ptr<HostKeys> host_keys_;
  rex::ScopeGuard host_keys_guard_;
};

REX_TITLE_APP(Merc2App)
