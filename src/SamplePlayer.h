#ifndef Sample_Player_h
#define Sample_Player_h

#include "Arduino.h"
#include "AudioConnections.h"
#include "SamplePlayerScreens.h"
#include "Settings.h"
#include "SharedTypes.h"
#include "custom-objects/wav_clip_loader.h"
#include "display_utils.h"
#include "idle_render.h"
#include "main_utils.h"
#include <ArduinoJson.h>
#include <NervousSuperMother.h>

// Replacement for screenManager->getShiftModifiers()
// SW2 (switch 0) = bit 0, SW3 (switch 1) = bit 4
static uint8_t g_shiftModifiers = 0;
inline uint8_t getShiftModifiers() {
  return g_shiftModifiers;
}
inline void setShiftModifiers(uint8_t sw2, uint8_t sw3) {
  g_shiftModifiers = sw2 | (sw3 << 4);
}
inline uint8_t getSw2() {
  return g_shiftModifiers & 0x0F;
}
inline uint8_t getSw3() {
  return (g_shiftModifiers >> 4) & 0x0F;
}

#ifndef DEVICE
#define DEVICE
NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

extern bool menuActive;

// Root file
// Sample base dir on SD card
const char *sampleplayerBaseDir = "/SAMPLES/";

/** Menu variables */
int sampleplayerStateEnc0 = 0;                 // Encoder 0 mode
int sampleplayerStateEnc1 = 1;                 // Encoder 1 mode
long player_index = 0;                         // Sample player index
long enc0_value = 0;                           // Encoder 0 value (not selected)
bool inverted = false;                         // Player index selected
int numDirectory = 0;                          // Actual directory number
int numFile = 0;                               // Actual file number
IdleNavState idleNavState = NAV_PLAYER_SELECT; // Idle screen navigation state

int i2s2VolumeValue = 5; // i2s2 input gain (0-100), default 5; persists across volume mode entries

float player1Pan = 0.5f; // 0.0 = full left, 0.5 = center, 1.0 = full right
float player2Pan = 0.5f;
float playerPan[NB_PLAYERS] = {0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};

void setPlayerPan(byte playerIndex, float pan) {
  if (playerIndex >= NB_PLAYERS)
    return;

  playerPan[playerIndex] = constrain(pan, 0.0f, 1.0f);
  byte mixerChannel = playerIndex;
  if (playerIndex == 3) {
    mixerChannel = 0;
  } else if (playerIndex == 4) {
    mixerChannel = 3;
  } else if (playerIndex >= 5) {
    mixerChannel = playerIndex - 4;
  }
  bool usesExtraMix = playerIndex == 3 || playerIndex >= 5;
  AudioMixer4 &leftMixer = usesExtraMix ? samplemixExtraL : samplemixL;
  AudioMixer4 &rightMixer = usesExtraMix ? samplemixExtraR : samplemixR;
  leftMixer.gain(mixerChannel, 0.5f * (1.0f - playerPan[playerIndex]));
  rightMixer.gain(mixerChannel, 0.5f * playerPan[playerIndex]);
}

// Speed floor for CV modulation: slider sets the min CV can reach (default 0)
float speedMin1 = 0.0f; // SLIDE3 -> playclip1
float speedMin2 = 0.0f; // SLIDE7 -> playclip2

// Per-player amplifier gain (default 5), restored on player select, persisted per player
int playerVolume[NB_PLAYERS] = {};
bool playerLoop[NB_PLAYERS] = {};

/** SD fs variables */
int totalDirectories = 0; // Total number of directories
EXTMEM Directories directoriesList[20];

/** Sample player variables */
char editableBank[NB_PLAYERS][100] = {};

/** Non-blocking loading animation state */
struct LoadingAnimation {
  elapsedMillis lastUpdate;
  int charIndex;
  bool active;
};

LoadingAnimation loadingAnimation = {0, 0, false};

/** Non-blocking sample load success timeout */
elapsedMillis sampleLoadSuccessTimer;
bool sampleLoadSuccess = false;

/** Loading state tracking */
long loadingClipIndex = -1;
int loadingRetryCount = 0;
const char *loadingMessage = "!  Loading sample  !";
WavClipLoader sampleClipLoader;
char patchSamplePaths[NB_PLAYERS][100] = {};
bool patchSampleLoadActive = false;
byte nextPatchSampleIndex = 0;

/**
 * Load a sample from the SD card.
 *
 * @param clipIndex the index of the clip to load
 *
 * @throws ErrorType if the sample fails to load
 */
AudioPlayClip *getPatchPlayerClip(byte playerIndex);

void load_sd_sample(long clipIndex) {
  loadingClipIndex = clipIndex;
  loadingRetryCount = 0;
  AudioPlayClip *clip = getPatchPlayerClip(clipIndex);
  if (clip)
    clip->stop();
  sampleClipLoader.begin(editableBank[clipIndex], recordclips[clipIndex].getClip(),
                         AUDIO_RECORD_CLIP_MAX_LENGTH);
  // Initialize non-blocking loading animation
  loadingAnimation.lastUpdate = 0;
  loadingAnimation.charIndex = 0;
  loadingAnimation.active = true;
  // Start EXTMEM clip-load spinner at col 19 row 2
  clipLoadSpinnerStart();
}

AudioPlayClip *getPatchPlayerClip(byte playerIndex) {
  switch (playerIndex) {
  case 0:
    return &playclip1;
  case 1:
    return &playclip2;
  case 2:
    return &playclip3;
  case 3:
    return &playclip4;
  default:
    return nullptr;
  }
}

void loadNextPatchSample() {
  while (nextPatchSampleIndex < 4) {
    byte playerIndex = nextPatchSampleIndex++;
    if (patchSamplePaths[playerIndex][0] == '\0')
      continue;

    AudioPlayClip *clip = getPatchPlayerClip(playerIndex);
    clip->stop();
    load_sd_sample(playerIndex);
    return;
  }

  patchSampleLoadActive = false;
  memset(patchSamplePaths, 0, sizeof(patchSamplePaths));
}

void loadPlayerPatchSamples(const char *const samplePaths[8]) {
  memset(patchSamplePaths, 0, sizeof(patchSamplePaths));
  for (byte playerIndex = 0; playerIndex < NB_PLAYERS; playerIndex++) {
    if (samplePaths[playerIndex][0] == '\0')
      continue;

    snprintf(patchSamplePaths[playerIndex], sizeof(patchSamplePaths[playerIndex]), "%s",
             samplePaths[playerIndex]);
    snprintf(editableBank[playerIndex], sizeof(editableBank[playerIndex]), "%s",
             samplePaths[playerIndex]);
  }

  patchSampleLoadActive = true;
  nextPatchSampleIndex = 0;
  loadNextPatchSample();
}

/**
 * Plays a sample based on the given input index.
 * Has there are only two trigger inputs, only playclip1 and playsdwav[0] are played throught.
 * Player index 1 and 5.
 *
 * @param inputIndex the index of the input
 *
 * @throws ErrorType if there is an error playing the sample
 */
void sampleplay(byte inputIndex) {
  if (inputIndex == 0) {
    playclip1.play();
    lcd.setCursor(18, 1);
    lcd.print("!");
  } else {
    if (editableBank[4][0] != '\0')
      playsdwavs[0].play(editableBank[4]);
    lcd.setCursor(19, 1);
    lcd.print("!");
  }
}

/**
 * Clears trigger character on the LCD display.
 *
 * @param inputIndex the index of the character to clear
 *
 * @return void
 *
 * @throws ErrorType This function does not throw any errors.
 */
void sampleclear(byte inputIndex) {
  lcd.setCursor(18 + int(inputIndex), 1);
  lcd.print(" ");
}

/** Sliders handlers */
void setSpeed1(byte inputIndex, unsigned int value, int diffToPrevious) {
  // Contextual mapping: check shift modifiers for slider context
  // SW2 held = LOOP context, SW3 held = CV/MOD context, default = SAMPLE
  uint8_t ctx = getShiftModifiers();
  (void)ctx; // Context used in T6 for parameter remapping
  speedMin1 = float(value) / float(32);
  playclip1.setSpeed(speedMin1);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%.1f", speedMin1);
  notifyHardwareParameter(5, "SPD", displayValue, (long)(speedMin1 * 100.0f), 0);
  settings.getData().speedMin1 = static_cast<uint16_t>(speedMin1 / 5.0f * 65535.0f);
  settings.save();
}

void setStart1(byte inputIndex, unsigned int value, int diffToPrevious) {
  float valflo = float(value) / float(127);
  playclip1.setStartPoint(valflo);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(valflo * 100));
  notifyHardwareParameter(-1, "STA", displayValue, 0);
}

void setEnd1(byte inputIndex, unsigned int value, int diffToPrevious) {
  // Contextual mapping: check shift modifiers for slider context
  uint8_t ctx = getShiftModifiers();
  (void)ctx; // Context used in T6 for parameter remapping
  float valflo = float(value) / float(127);
  playclip1.setEndPoint(valflo);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(valflo * 100));
  notifyHardwareParameter(-1, "END", displayValue, 0);
}

void setLoopStartPoint1(byte inputIndex, unsigned int value, int diffToPrevious) {
  // Contextual mapping: check shift modifiers for slider context
  uint8_t ctx = getShiftModifiers();
  (void)ctx; // Context used in T6 for parameter remapping
  float valflo = float(value) / float(127);
  playclip1.setLoopStartPoint(valflo);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(valflo * 100));
  notifyHardwareParameter(6, "LST", displayValue, (long)(valflo * 100.0f), 0);
}

void setLoopEndPoint1(byte inputIndex, unsigned int value, int diffToPrevious) {
  // Contextual mapping: check shift modifiers for slider context
  uint8_t ctx = getShiftModifiers();
  (void)ctx; // Context used in T6 for parameter remapping
  float valflo = float(value) / float(127);
  playclip1.setLoopEndPoint(valflo);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(valflo * 100));
  notifyHardwareParameter(-1, "LND", displayValue, 0);
}

void setLoopCrossfade1(byte inputIndex, unsigned int value, int diffToPrevious) {
  // Contextual mapping: check shift modifiers for slider context
  uint8_t ctx = getShiftModifiers();
  (void)ctx; // Context used in T6 for parameter remapping
  float valflo = float(value) / float(127);
  playclip1.setLoopCrossFade(valflo);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(valflo * 100));
  notifyHardwareParameter(-1, "XFD", displayValue, 0);
}

// Player 2 slider handlers (mirrors player 1 on slides 5-8)
void setStart2(byte inputIndex, unsigned int value, int diffToPrevious) {
  // Contextual mapping: check shift modifiers for slider context
  uint8_t ctx = getShiftModifiers();
  (void)ctx; // Context used in T6 for parameter remapping
  float valflo = float(value) / float(127);
  playclip2.setStartPoint(valflo);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(valflo * 100));
  notifyHardwareParameter(-1, "STA", displayValue, 0);
}

void setEnd2(byte inputIndex, unsigned int value, int diffToPrevious) {
  // Contextual mapping: check shift modifiers for slider context
  uint8_t ctx = getShiftModifiers();
  (void)ctx; // Context used in T6 for parameter remapping
  float valflo = float(value) / float(127);
  playclip2.setEndPoint(valflo);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(valflo * 100));
  notifyHardwareParameter(-1, "END", displayValue, 0);
}

void setSpeed2(byte inputIndex, unsigned int value, int diffToPrevious) {
  // Contextual mapping: check shift modifiers for slider context
  uint8_t ctx = getShiftModifiers();
  (void)ctx; // Context used in T6 for parameter remapping
  speedMin2 = float(value) / float(32);
  playclip2.setSpeed(speedMin2);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%.1f", speedMin2);
  notifyHardwareParameter(5, "SPD", displayValue, (long)(speedMin2 * 100.0f), 4);
  settings.getData().speedMin2 = static_cast<uint16_t>(speedMin2 / 5.0f * 65535.0f);
  settings.save();
}

void setLoopStartPoint2(byte inputIndex, unsigned int value, int diffToPrevious) {
  // Contextual mapping: check shift modifiers for slider context
  uint8_t ctx = getShiftModifiers();
  (void)ctx; // Context used in T6 for parameter remapping
  float valflo = float(value) / float(127);
  playclip2.setLoopStartPoint(valflo);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(valflo * 100));
  notifyHardwareParameter(6, "LST", displayValue, (long)(valflo * 100.0f), 4);
}

void setPan1(byte inputIndex, unsigned int value, int diffToPrevious) {
  player1Pan = 1.0f - value / 127.0f;
  setPlayerPan(0, player1Pan);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(player1Pan * 100));
  notifyHardwareParameter(4, "PAN", displayValue, (long)(player1Pan * 100.0f), 0);
  settings.getData().player1Pan = static_cast<uint16_t>(player1Pan * 1023.0f);
  settings.getData().playerPan[0] = static_cast<uint16_t>(player1Pan * 1023.0f);
  settings.save();
}

void setPan2(byte inputIndex, unsigned int value, int diffToPrevious) {
  player2Pan = 1.0f - value / 127.0f;
  setPlayerPan(1, player2Pan);
  char displayValue[5];
  snprintf(displayValue, sizeof(displayValue), "%u%%", (unsigned)(player2Pan * 100));
  notifyHardwareParameter(4, "PAN", displayValue, (long)(player2Pan * 100.0f), 1);
  settings.getData().player2Pan = static_cast<uint16_t>(player2Pan * 1023.0f);
  settings.getData().playerPan[1] = static_cast<uint16_t>(player2Pan * 1023.0f);
  settings.save();
}

void setLoop1(byte inputIndex, bool value) {
  playclip1.loop(value);
  notifyHardwareParameter(-1, "LOP", value ? "ON" : "OFF", 0);
}

/** Encoder 0 handlers — navigate screens with direction awareness.
 * EncoderReader passes an absolute, dedented value (abs(raw)/4) that wraps
 * between 0 and its configured max, so direction is derived from the delta
 * against the previous invocation, unwrapped at the boundary.
 */
void spFileBrowserConfirm(); // defined below; confirms dir/file selection

static byte fileBrowserLevel = 0; // 0 = pick directory, 1 = pick file

/** Confirm the file-browser selection (dir -> file -> load into player). */
void spFileBrowserConfirm() {
  if (fileBrowserLevel == 0) {
    fileBrowserLevel = 1;
    device->updateEncodeursMaxValue(1, directoriesList[numDirectory].numberFile - 1);
    device->updateEncodeursValue(1, numFile);
    return;
  }

  // Load selected file into current player (restores original bank behavior)
  snprintf(editableBank[player_index], sizeof(editableBank[player_index]), "%s%s/%s",
           sampleplayerBaseDir, directoriesList[numDirectory].directory.c_str(),
           directoriesList[numDirectory].files[numFile].c_str());
  if (!hasSD || !SD.exists(editableBank[player_index])) {
    device->updateLine(1, "! No sample file !");
  } else if (player_index < 4 && recordclips[player_index].getClip() == NULL) {
    device->updateLine(1, "! EXTMEM alloc fail!");
  } else if (player_index < 4) {
    load_sd_sample(player_index);
  } else {
    device->updateLine(1, "! Sample ready    !");
  }
  settings.getData().player_index = player_index;
  settings.save();

  fileBrowserLevel = 0;
  device->updateEncodeursMaxValue(1, totalDirectories - 1);
  device->updateEncodeursValue(1, numDirectory);
  // screenManager->popScreen() removed - LCDML handles navigation
}

void doublePressHandler1(byte inputIndex) {
  // LCDML handles encoder 1 double press for menu navigation (see main.cpp)
  (void)inputIndex;
}

void simplePressHandler1(byte inputIndex) {
  // LCDML handles encoder 1 press for menu navigation (see main.cpp)
  (void)inputIndex;
}

/** CVs handlers */
void onCV(byte inputIndex, unsigned int value, int diffToPrevious) {
  Serial.print("CV : ");
  Serial.println(inputIndex);
  switch (inputIndex) {
  case 0:
    playclip1.setSpeed(
      constrain(speedMin1 + (1.0f - value / 1024.0f) * (5.0f - speedMin1), speedMin1, 5.0f));
    break;

  case 1:
    playclip2.setSpeed(
      constrain(speedMin2 + (1.0f - value / 1024.0f) * (5.0f - speedMin2), speedMin2, 5.0f));
    break;

  case 2:
    playclip3.setSpeed(constrain((1.0f - value / 1024.0f) * 5.0f, 0.0f, 5.0f));
    break;

  case 3:
    playclip4.setSpeed(constrain((1.0f - value / 1024.0f) * 5.0f, 0.0f, 5.0f));
    break;
  }
  settings.save();
}

/** MIDI handlers */
void OnNoteOff(byte channel, byte note, byte velocity) {
#ifdef DEBUG
  String line = "MIDI " + String(channel) + " : " + String(note);
  device->updateLine(2, line);
  Serial.println(line);
#endif
}

void OnNoteOn(byte channel, byte note, byte velocity) {
  switch (note) {
  case 0:
    if (editableBank[0][0] != '\0')
      playclip1.play();
    break;

  case 1:
    if (editableBank[1][0] != '\0')
      playclip2.play();
    break;

  case 2:
    if (editableBank[2][0] != '\0')
      playclip3.play();
    break;

  case 3:
    if (editableBank[3][0] != '\0')
      playclip4.play();
    break;

  case 4:
    if (editableBank[4][0] != '\0')
      playsdwavs[0].play(editableBank[4]);
    break;

  case 5:
    if (editableBank[5][0] != '\0')
      playsdwavs[1].play(editableBank[5]);
    break;

  case 6:
    if (editableBank[6][0] != '\0')
      playsdwavs[2].play(editableBank[6]);
    break;

  case 7:
    if (editableBank[7][0] != '\0')
      playsdwavs[3].play(editableBank[7]);
    break;

  default:
    break;
  }
#ifdef DEBUG
  String line = "MIDI " + String(channel) + " : " + String(note);
  device->updateLine(2, line);
  Serial.println(line);
#endif
}

/** Update the non-blocking loading animation */
void updateLoadingAnimation() {
  if (!loadingAnimation.active || loadingClipIndex < 0)
    return;

  sampleClipLoader.update();
  if (sampleClipLoader.isFinished()) {
    AudioPlayClip *clip = getPatchPlayerClip(loadingClipIndex);
    if (sampleClipLoader.wasSuccessful() && clip) {
      clip->setClip(recordclips[loadingClipIndex].getClip(), sampleClipLoader.lengthBlocks());
      sampleLoadSuccess = true;
      sampleLoadSuccessTimer = 0;
    } else {
      lcd.setCursor(0, 0);
      lcd.print("!Fail to load sample!");
    }

    loadingAnimation.active = false;
    loadingClipIndex = -1;
    // Stop EXTMEM clip-load spinner
    clipLoadSpinnerStop();
    device->refreshDisplay(true);
    if (patchSampleLoadActive)
      loadNextPatchSample();
    return;
  }
}

/**
 * T6: render a playhead bar with the loop region highlighted.
 *
 * Columns inside the loop region show the FULL bar char; outside EMPTY.
 * The playhead position is drawn as a solid block (0xFF) over the bar.
 *
 * @param line        LCD row (0 or 1)
 * @param startCol    first column of the bar
 * @param width       bar width in characters
 * @param playheadPos playhead position, 0..1 (playclip.getCurrentPosition())
 * @param loopStart   loop start, 0..1
 * @param loopEnd     loop end, 0..1
 */
void renderPlayheadBar(byte line, byte startCol, byte width, float playheadPos, float loopStart,
                       float loopEnd) {
  loopStart = constrain(loopStart, 0.0f, 1.0f);
  loopEnd = constrain(loopEnd, 0.0f, 1.0f);
  playheadPos = constrain(playheadPos, 0.0f, 1.0f);

  byte phCol = (byte)(playheadPos * (width - 1) + 0.5f);
  for (byte i = 0; i < width; i++) {
    float pos = (float)i / (float)(width - 1);
    byte c = (pos >= loopStart && pos <= loopEnd) ? 4 : 0; // BAR_FULL / BAR_EMPTY
    if (i == phCol)
      c = 0xFF; // playhead marker: solid block overwrites the bar char
    lcd.setCursor(startCol + i, line);
    lcd.write(c);
  }
}

// sp_render_callback removed (ScreenManager deleted)

/**
 * Recursively lists all directories and files within a given directory.
 *
 * @param dir The directory to list.
 *
 * @throws ErrorType If there is an error accessing the directory.
 */
void listDirectories(File dir) {
  while (true) {
    File entry = dir.openNextFile();
    if (!entry) {
      // no more files
      directoriesList[numDirectory].numberFile = numFile;
      break;
    }
    if (entry.isDirectory()) {
      directoriesList[numDirectory].directory = String(entry.name());
      numFile = 0;
      Serial.print(entry.name());
      Serial.println("/");
      listDirectories(entry);
      numDirectory++;
    } else {
      Serial.print("\t\t");
      Serial.println(entry.name());
      // files have sizes, directories do not
      directoriesList[numDirectory].files[numFile] = String(entry.name());
      numFile++;
    }
    entry.close();
  }
}

/**
 * Initializes the sample player banks.
 *
 * @return void
 */
void initSpBanks() {
  if (hasSD) {
    // Open file for reading
    File root = SD.open(sampleplayerBaseDir);
    listDirectories(root);

    Serial.println(numDirectory);
    totalDirectories = numDirectory;
    for (int i = 0; i < numDirectory; i++) {
      Serial.print(directoriesList[i].directory);
      Serial.print(" -> ");
      Serial.println(directoriesList[i].numberFile);
      for (int j = 0; j < directoriesList[i].numberFile; j++) {
        Serial.print("\t");
        Serial.println(directoriesList[i].files[j]);
      }
    }
    numFile = 0;
    numDirectory = 0;
  }
  return;
}

/**
 * Initializes the SpAudio objects.
 */
void initSpAudioObjects() {
  // Set mixers gain
  AudioNoInterrupts();
  for (int i = 0; i < 4; i++) {
    samplemixL.gain(i, 0.5);
    samplemixR.gain(i, 0.5);
    samplemixExtraL.gain(i, 0.5);
    samplemixExtraR.gain(i, 0.5);
  }

  for (int i = 0; i < 8; i++) {
    amplifiers[i].gain(5);
    playerVolume[i] = 5;
    playerPan[i] = settings.getData().playerPan[i] / 1023.0f;
    setPlayerPan(i, playerPan[i]);
  }

  sp_postmix_amp_L.gain(1.0f);
  sp_postmix_amp_R.gain(1.0f);

  // Unmute USB input channel (channel 2) on master mix
  masterMixL.gain(2, 1.0f);
  masterMixR.gain(2, 1.0f);

  AudioInterrupts();
}

/**
 * Initializes the SP handlers for the device.
 *
 * @return void
 */
void initSpHandlers() {
  device->setHandleRisingTrigger(0, sampleclear);
  device->setHandleRisingTrigger(1, sampleclear);
  device->setHandleFallingTrigger(0, sampleplay);
  device->setHandleFallingTrigger(1, sampleplay);

  // Initialize encoder 1 for idle nav state machine (player select: 0-7)
  device->updateEncodeursMaxValue(1, 7);
  device->updateEncodeursValue(1, player_index);

  // Encoder/press handlers for menu are now in main.cpp (LCDML)
  // Old screen navigation handlers removed

  // Mux handlers (SLIDE1-8, POT1-2) are now registered in main.cpp::setup()

  device->setHandleCVChange(0, onCV);
  device->setHandleCVChange(1, onCV);
  device->setHandleCVChange(2, onCV);
  device->setHandleCVChange(3, onCV);

  device->setHandleSwitchChange(0, setLoop1);

  MIDI.setHandleNoteOff(OnNoteOff);
  MIDI.setHandleNoteOn(OnNoteOn);
  usbMIDI.setHandleNoteOff(OnNoteOff);
  usbMIDI.setHandleNoteOn(OnNoteOn);
}

/**
 * Initializes the sample player :
 *  -> Read SD card and fill banks
 *  -> Initialize audio objects
 *  -> Initialize device handlers
 *  -> Refresh the display
 *
 * @throws ErrorType description of error
 */
void setupSampleplayer() {
  initSpBanks();
  initSpAudioObjects();
  initSpHandlers();
  device->refreshDisplay();
}

#endif