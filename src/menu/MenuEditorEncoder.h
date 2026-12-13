#ifndef MENU_EDITOR_ENCODER_H
#define MENU_EDITOR_ENCODER_H

// Hardware adapter for custom menu editors. UiContext routes their input
// through ENC2 (reader index 1), so range and value updates must use it too.
template<typename Device>
inline void setMenuEditorEncoder(Device &device, long maxValue, long value) {
  device.updateEncodeursMaxValue(1, maxValue);
  device.updateEncodeursValue(1, value);
}

template<typename Device> inline void setMenuEditorEncoderValue(Device &device, long value) {
  device.updateEncodeursValue(1, value);
}

#endif // MENU_EDITOR_ENCODER_H
