// Placeholder — the I2C SSD1306 target lands with the Phase 4 wiring.
#include "OledTarget.h"

namespace nsg {
namespace ui {

void OledTarget::init(daisy::DaisySeed &hw) { (void)hw; }

void OledTarget::render(const OledCanvas &canvas) { (void)canvas; }

} // namespace ui
} // namespace nsg