#ifndef NERVOUS_SUPER_GIRL_PIN_MAP_H
#define NERVOUS_SUPER_GIRL_PIN_MAP_H

// ============================================================
// PIN MAP — NervousSuperGirl panel on Daisy Seed3.
//
// Source of truth: ~/Downloads/NervousSuperGirl/daisy_version/work/facts.md
// (40/40 Seed3 pins verified against the Seed3 datasheet Table 2 × netlist).
// Every constant below carries its Seed3 pin name + net.
// ============================================================

#include "daisy_seed.h"

namespace nsg {

using daisy::Pin;

// ---- CD4052B mux (U4): A(10)→D27/PG9, B(9)→A11/D28/PA2 -------------------
// Y0-Y3(1/5/2/4) ← POT1-4 wipers; X0-X3(12/14/15/11) ← SLIDE1-4 wipers;
// YCOM(3) → A5/D20/PC1 (ADC5); XCOM(13) → A4/D19/PA6 (ADC4).
constexpr Pin PIN_MUX_A = Pin(daisy::PORTG, 9);  // D27
constexpr Pin PIN_MUX_B = Pin(daisy::PORTA, 2);  // A11/D28
constexpr Pin PIN_XCOM  = Pin(daisy::PORTA, 6);  // A4/D19  — sliders common
constexpr Pin PIN_YCOM  = Pin(daisy::PORTC, 1);  // A5/D20  — pots common

// ---- CV jacks: op-amp ch out → 100Ω → ADC0-3 (pins 22-25) ----------------
constexpr Pin PIN_CV1 = Pin(daisy::PORTC, 0);  // A0/D15
constexpr Pin PIN_CV2 = Pin(daisy::PORTA, 3);  // A1/D16
constexpr Pin PIN_CV3 = Pin(daisy::PORTB, 1);  // A2/D17 (not 5V-tolerant)
constexpr Pin PIN_CV4 = Pin(daisy::PORTA, 7);  // A3/D18 (not 5V-tolerant)

// ---- master volume pot (VOL wiper) → ADC6/PC4 (pin 28) --------------------
constexpr Pin PIN_VOL = Pin(daisy::PORTC, 4);  // A6/D21 (not 5V-tolerant)

// ---- encoders: ENC1 A/B/SW → D7/D8/D9; ENC2 A/B/SW → D10/D0/D26 ----------
constexpr Pin PIN_ENC1_A  = Pin(daisy::PORTG, 10);  // D7
constexpr Pin PIN_ENC1_B  = Pin(daisy::PORTG, 11);  // D8
constexpr Pin PIN_ENC1_SW = Pin(daisy::PORTB, 4);   // D9
constexpr Pin PIN_ENC2_A  = Pin(daisy::PORTB, 5);   // D10
constexpr Pin PIN_ENC2_B  = Pin(daisy::PORTB, 12);  // D0
constexpr Pin PIN_ENC2_SW = Pin(daisy::PORTD, 11);  // D26

// ---- analog channel order (the AdcHandle config array order = rank) ------
// GetFloat(chn) indexes THIS order, not the STM32 channel number.
enum AnalogChannel : uint8_t {
  ANA_CV1 = 0,  // jack CV1
  ANA_CV2,      // jack CV2
  ANA_CV3,      // jack CV3
  ANA_CV4,      // jack CV4
  ANA_XCOM,     // CD4052B X common (SLIDE1-4)
  ANA_YCOM,     // CD4052B Y common (POT1-4)
  ANA_VOL,      // master volume pot
  ANA_COUNT
};

} // namespace nsg

#endif // NERVOUS_SUPER_GIRL_PIN_MAP_H
