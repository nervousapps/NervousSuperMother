#include "NervousSuperGirl.h"

namespace nsg {

NervousSuperGirl *NervousSuperGirl::instance = nullptr;

NervousSuperGirl::NervousSuperGirl() = default;

NervousSuperGirl::~NervousSuperGirl() = default;

void NervousSuperGirl::init(daisy::DaisySeed &hw, daisy::AdcChannelConfig *adcCfg) {
  hw_ = &hw;

  // 7 analog channels in AnalogChannel order (see PinMap.h): CV1-4, XCOM,
  // YCOM, VOL. Continuous circular DMA (no libDaisy mux cycling — the
  // CD4052B select lines are driven here with a settling interval).
  adcCfg[ANA_CV1].InitSingle(PIN_CV1);
  adcCfg[ANA_CV2].InitSingle(PIN_CV2);
  adcCfg[ANA_CV3].InitSingle(PIN_CV3);
  adcCfg[ANA_CV4].InitSingle(PIN_CV4);
  adcCfg[ANA_XCOM].InitSingle(PIN_XCOM);
  adcCfg[ANA_YCOM].InitSingle(PIN_YCOM);
  adcCfg[ANA_VOL].InitSingle(PIN_VOL);
  hw.adc.Init(adcCfg, ANA_COUNT, daisy::AdcHandle::OverSampling::OVS_4);
  hw.adc.Start();

  // CD4052B select lines (both commons switch together).
  muxSelA_.Init(PIN_MUX_A, daisy::GPIO::Mode::OUTPUT);
  muxSelB_.Init(PIN_MUX_B, daisy::GPIO::Mode::OUTPUT);

  muxReader_.init(&hw.adc, &muxSelA_, &muxSelB_);
  cvReader_.init(&hw.adc);
  volumeReader_.init(&hw.adc);

  EncoderReader::Pins encPins[EncoderReader::NUM_ENCODERS] = {
      {PIN_ENC1_A, PIN_ENC1_B, PIN_ENC1_SW},
      {PIN_ENC2_A, PIN_ENC2_B, PIN_ENC2_SW},
  };
  encoderReader_.init(encPins);
}

void NervousSuperGirl::update() {
  muxReader_.scan();
  cvReader_.update();
  volumeReader_.update();
  encoderReader_.update();

  uint32_t now = daisy::System::GetNow();
  if (displayRefresh_ != nullptr && (now - lastDisplayAt_) >= DISPLAY_INTERVAL_MS) {
    lastDisplayAt_ = now;
    displayRefresh_();
  }
}

// ---- handler registration -> reader seams -------------------------------

void NervousSuperGirl::setHandleMuxControlChange(uint8_t controlIndex,
                                                 MuxControlChangeCallback fptr) {
  // Control-map inventory order: 0-3 = POT1-4 (Y common), 4-7 = SLIDE1-4
  // (X common). Kept in sync with src/ControlMap.h (CTRL_POT_FIRST=0,
  // CTRL_SLIDE_FIRST=4, CTRL_CV_FIRST=8).
  if (controlIndex < MuxReader::NUM_CHANNELS) {
    muxReader_.setPotHandler(controlIndex, fptr);
  } else if (controlIndex < 2 * MuxReader::NUM_CHANNELS) {
    muxReader_.setSliderHandler(controlIndex - MuxReader::NUM_CHANNELS, fptr);
  }
}

void NervousSuperGirl::setHandleCVChange(uint8_t cvIndex, CVChangeCallback fptr) {
  cvReader_.setCvHandler(cvIndex, fptr);
}

void NervousSuperGirl::setHandleCVGate(CVGateCallback fptr) {
  cvReader_.setGateHandler(fptr);
}

void NervousSuperGirl::setHandleVolChange(VolChangeCallback fptr) {
  volumeReader_.setHandler(fptr);
}

void NervousSuperGirl::setHandleEncoderChange(uint8_t index, EncoderChangeCallback fptr) {
  encoderReader_.setHandler(index, fptr);
}

void NervousSuperGirl::setHandleSwitchChange(uint8_t index, SwitchChangeCallback fptr) {
  encoderReader_.setSwitchHandler(index, fptr);
}

void NervousSuperGirl::setHandlePress(uint8_t index, PressCallback fptr) {
  encoderReader_.setPressHandler(index, fptr);
}

void NervousSuperGirl::setHandleLongPress(uint8_t index, LongPressCallback fptr) {
  encoderReader_.setLongPressHandler(index, fptr);
}

void NervousSuperGirl::setHandleDoublePress(uint8_t index, DoublePressCallback fptr) {
  encoderReader_.setDoublePressHandler(index, fptr);
}

// ---- encoder contract ----------------------------------------------------

void NervousSuperGirl::updateEncodeursMaxValue(uint8_t index, long encoderMax) {
  encoderReader_.setMaxValue(index, encoderMax);
}

void NervousSuperGirl::updateEncodeursValue(uint8_t index, long encoderValue) {
  encoderReader_.setValue(index, encoderValue);
}

void NervousSuperGirl::setCustomDisplayRefresh(void (*fptr)()) {
  displayRefresh_ = fptr;
  lastDisplayAt_ = 0; // fire on the first update() pass
}

} // namespace nsg
