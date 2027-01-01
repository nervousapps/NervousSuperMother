// Placeholder — the screen implementations land with the Phase 4 wiring.
#include "MenuScreens.h"

namespace nsg {
namespace ui {

void menuScreensInit() {}
void menuScreensTick(uint32_t nowMs) { (void)nowMs; }
void menuScreensRender(OledCanvas &c, uint32_t nowMs) {
  (void)c;
  (void)nowMs;
}

} // namespace ui
} // namespace nsg