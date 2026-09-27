#ifndef Sample_Player_h
#define Sample_Player_h

#include "Arduino.h"
#include <ArduinoJson.h>
#include <NervousSuperMother.h>
#include "AudioConnections.h"
#include "main_utils.h"
#include "display_utils.h"
#include "Settings.h"

#ifndef DEVICE
#define DEVICE
NervousSuperMother *device = NervousSuperMother::getInstance();
#endif

// Root file
// Sample base dir on SD card
const char *sampleplayerBaseDir = "/SAMPLES/";

/** Menu variables */
int sampleplayerStateEnc0 = 0;     // Encoder 0 mode
int sampleplayerStateEnc1 = 1;     // Encoder 1 mode
long player_index = 0;             // Sample player index
long enc0_value = 0;               // Encoder 0 value (not selected)
bool inverted = false;             // Player index selected
int numDirectory = 0;              // Actual directory number
int numFile = 0;                   // Actual file number

int i2s2VolumeValue = 5;           // i2s2 input gain (0-100), default 5; persists across volume mode entries

float player1Pan = 0.5f;  // 0.0 = full left, 0.5 = center, 1.0 = full right
float player2Pan = 0.5f;

// Speed floor for CV modulation: slider sets the min CV can reach (default 0)
float speedMin1 = 0.0f;  // SLIDE3 -> playclip1
float speedMin2 = 0.0f;  // SLIDE7 -> playclip2

// Per-player amplifier gain (default 5), restored on player select, persisted per player
int playerVolume[NB_PLAYERS] = {};

/** SD fs variables */
struct Directories
{
  String directory;
  String files[150];
  int numberFile;
};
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
const char* loadingMessage = "!  Loading sample  !";

/**
 * Load a sample from the SD card.
 *
 * @param clipIndex the index of the clip to load
 *
 * @throws ErrorType if the sample fails to load
 */
void load_sd_sample(long clipIndex)
{
  loadingClipIndex = clipIndex;
  loadingRetryCount = 0;
  // Start recording
  recordclips[clipIndex].startRecording();
  // Play sample
  inputwavs[clipIndex].play(editableBank[clipIndex]);
  // Initialize non-blocking loading animation
  loadingAnimation.lastUpdate = 0;
  loadingAnimation.charIndex = 0;
  loadingAnimation.active = true;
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
void sampleplay(byte inputIndex)
{
  if (inputIndex == 0)
  {
    playclip1.play();
    lcd.setCursor(18, 1);
    lcd.print("!");
  }
  else
  {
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
void sampleclear(byte inputIndex)
{
  lcd.setCursor(18 + int(inputIndex), 1);
  lcd.print(" ");
}

/** Sliders handlers */
void setSpeed1(byte inputIndex, unsigned int value, int diffToPrevious)
{
  speedMin1 = float(value) / float(32);
  playclip1.setSpeed(speedMin1);
  device->updateLine(2, "SPEED 1 : " + String(speedMin1));
  settings.getData().speedMin1 = static_cast<uint16_t>(speedMin1 / 5.0f * 65535.0f);
  settings.save();
}

void setStart1(byte inputIndex, unsigned int value, int diffToPrevious)
{
  float valflo = float(value) / float(127);
  playclip1.setStartPoint(valflo);
  device->updateLine(2, "START 1 : " + String(valflo));
}

void setEnd1(byte inputIndex, unsigned int value, int diffToPrevious)
{
  float valflo = float(value) / float(127);
  playclip1.setEndPoint(valflo);
  device->updateLine(2, "END 1 : " + String(valflo));
}

void setLoopStartPoint1(byte inputIndex, unsigned int value, int diffToPrevious)
{
  float valflo = float(value) / float(127);
  playclip1.setLoopStartPoint(valflo);
  device->updateLine(2, "LOOP START 1 : " + String(valflo));
}

void setLoopEndPoint1(byte inputIndex, unsigned int value, int diffToPrevious)
{
  float valflo = float(value) / float(127);
  playclip1.setLoopEndPoint(valflo);
  device->updateLine(2, "LOOP END 1 : " + String(valflo));
}

void setLoopCrossfade1(byte inputIndex, unsigned int value, int diffToPrevious)
{
  float valflo = float(value) / float(127);
  playclip1.setLoopCrossFade(valflo);
  device->updateLine(2, "LOOP CROSS 1 : " + String(valflo));
}

// Player 2 slider handlers (mirrors player 1 on slides 5-8)
void setStart2(byte inputIndex, unsigned int value, int diffToPrevious)
{
  float valflo = float(value) / float(127);
  playclip2.setStartPoint(valflo);
  device->updateLine(2, "START 2 : " + String(valflo));
}

void setEnd2(byte inputIndex, unsigned int value, int diffToPrevious)
{
  float valflo = float(value) / float(127);
  playclip2.setEndPoint(valflo);
  device->updateLine(2, "END 2 : " + String(valflo));
}

void setSpeed2(byte inputIndex, unsigned int value, int diffToPrevious)
{
  speedMin2 = float(value) / float(32);
  playclip2.setSpeed(speedMin2);
  device->updateLine(2, "SPEED 2 : " + String(speedMin2));
  settings.getData().speedMin2 = static_cast<uint16_t>(speedMin2 / 5.0f * 65535.0f);
  settings.save();
}

void setLoopStartPoint2(byte inputIndex, unsigned int value, int diffToPrevious)
{
  float valflo = float(value) / float(127);
  playclip2.setLoopStartPoint(valflo);
  device->updateLine(2, "LOOP START 2 : " + String(valflo));
}


void setPan1(byte inputIndex, unsigned int value, int diffToPrevious)
{
  player1Pan = 1.0f - value / 127.0f;
  float leftGain = 0.5f * (1.0f - player1Pan);
  float rightGain = 0.5f * player1Pan;
  samplemixL.gain(0, leftGain);
  samplemixR.gain(0, rightGain);
  device->updateLine(2, "PAN 1 : " + String(player1Pan, 2));
  settings.getData().player1Pan = static_cast<uint16_t>(player1Pan * 1023.0f);
  settings.save();
}

void setPan2(byte inputIndex, unsigned int value, int diffToPrevious)
{
  player2Pan = 1.0f - value / 127.0f;
  float leftGain = 0.5f * (1.0f - player2Pan);
  float rightGain = 0.5f * player2Pan;
  samplemixL.gain(1, leftGain);
  samplemixR.gain(1, rightGain);
  device->updateLine(2, "PAN 2 : " + String(player2Pan, 2));
  settings.getData().player2Pan = static_cast<uint16_t>(player2Pan * 1023.0f);
  settings.save();
}

void setLoop1(byte inputIndex, bool value)
{
  playclip1.loop(value);
  device->updateLine(2, "LOOP ENABLED 1 : " + String(value));
}

/** Encoder 0 handlers */
void encoderHandler0(byte inputIndex, long value)
{
  switch (sampleplayerStateEnc0)
  {
  case 0:
    enc0_value = value;
    inverted = false;
    write_special_char(enc0_value, inverted);
    break;

  case 1:
    // Adjust player volume
    playerVolume[player_index] = value;
    amplifiers[player_index].gain(value);
    device->updateLine(1, "VOL player " + String(player_index) + " : " + String(value));
    settings.getData().playerVolume[player_index] = value;
    settings.save();
    break;
  }
}

void simplePressHandler0(byte inputIndex)
{
  switch (sampleplayerStateEnc0)
  {
  case 0:
    device->updateEncodeursMaxValue(0, 128);
    player_index = enc0_value;
    // Restore saved volume (default 5). Seed the encoder with the saved value
    // (not 0) so the next scan can't fire a case-1 callback that clobbers it to 0.
    amplifiers[player_index].gain(playerVolume[player_index]);
    device->updateEncodeursValue(0, playerVolume[player_index]);
    inverted = true;
    write_special_char(player_index, inverted);
    sampleplayerStateEnc0 = 1;
    settings.getData().player_index = player_index;
    settings.save();
    break;
  }
}

void doublePressHandler0(byte inputIndex)
{
  switch (sampleplayerStateEnc0)
  {
  case 1:
    device->updateEncodeursMaxValue(0, NB_PLAYERS - 1);
    device->updateEncodeursValue(0, player_index);
    inverted = false;
    write_special_char(player_index, inverted);
    sampleplayerStateEnc0 = 0;
    settings.getData().player_index = player_index;
    settings.save();
    break;
  }
}

/** Encoder 1 handlers */
void encoderHandler1(byte inputIndex, long value)
{
  switch (sampleplayerStateEnc1)
  {
  case 0:
    // Volume — control i2s2 input gain (0-100)
    i2s2VolumeValue = value;
    masterMixL.gain(1, i2s2VolumeValue / 100.0f);
    masterMixR.gain(1, i2s2VolumeValue / 100.0f);
    device->updateLine(1, "VOL i2s2 : " + String(value));
    settings.getData().i2s2VolumeValue = i2s2VolumeValue;
    settings.save();
    break;

  case 1:
    Serial.print(value);
    Serial.print(" : ");
    Serial.println(directoriesList[numDirectory].directory);
    numDirectory = int(value);
    device->updateLine(1, ">" + directoriesList[numDirectory].directory);
    settings.getData().numDirectory = numDirectory;
    settings.save();
    break;

  case 2:
    Serial.print(value);
    Serial.print(" : ");
    Serial.println(directoriesList[numDirectory].files[numFile]);
    numFile = value;
    device->updateLine(2, ">" + directoriesList[numDirectory].files[numFile]);
    settings.getData().numFile = numFile;
    settings.save();
    break;
  }
}

void doublePressHandler1(byte inputIndex)
{
  switch (sampleplayerStateEnc1)
  {
  case 2:
    device->updateEncodeursMaxValue(1, totalDirectories - 1);
    device->updateEncodeursValue(1, numDirectory);
    device->updateLine(1, ">" + directoriesList[numDirectory].directory);
    device->updateLine(2, " ");
    sampleplayerStateEnc1 = 1;
    settings.getData().numDirectory = numDirectory;
    settings.save();
    break;

  case 1:
    // Enter volume mode — default to 5, recover previous value
    device->updateEncodeursMaxValue(1, 100);
    device->updateEncodeursValue(1, i2s2VolumeValue);
    device->updateLine(1, "VOL i2s2 : " + String(i2s2VolumeValue));
    device->updateLine(2, " ");
    sampleplayerStateEnc1 = 0;
    settings.getData().i2s2VolumeValue = i2s2VolumeValue;
    settings.save();
    break;

  case 0:
    // Exit volume mode — recover previous directory selection
    device->updateEncodeursMaxValue(1, totalDirectories - 1);
    device->updateEncodeursValue(1, numDirectory);
    device->updateLine(1, ">" + directoriesList[numDirectory].directory);
    device->updateLine(2, " ");
    sampleplayerStateEnc1 = 1;
    settings.getData().numDirectory = numDirectory;
    settings.save();
    break;
  }
}

void simplePressHandler1(byte inputIndex)
{
  switch (sampleplayerStateEnc1)
  {
  case 0:
    // Exit volume mode back to directory selection
    device->updateEncodeursMaxValue(1, totalDirectories - 1);
    device->updateEncodeursValue(1, numDirectory);
    device->updateLine(1, ">" + directoriesList[numDirectory].directory);
    device->updateLine(2, " ");
    sampleplayerStateEnc1 = 1;
    settings.getData().numDirectory = numDirectory;
    settings.save();
    break;

  case 1:
    device->updateEncodeursMaxValue(1, directoriesList[numDirectory].numberFile - 1);
    device->updateEncodeursValue(1, numFile);
    device->updateLine(1, " " + directoriesList[numDirectory].directory);
    device->updateLine(2, ">" + directoriesList[numDirectory].files[numFile]);
    sampleplayerStateEnc1 = 2;
    settings.getData().numFile = numFile;
    settings.save();
    break;

  case 2:
    snprintf(editableBank[player_index], sizeof(editableBank[player_index]),
             "%s%s/%s",
             sampleplayerBaseDir,
             directoriesList[numDirectory].directory.c_str(),
             directoriesList[numDirectory].files[numFile].c_str());
    if (!hasSD || !SD.exists(editableBank[player_index]))
    {
      device->updateLine(1, "! No sample file !");
      device->refreshDisplay(true);
    }
    else if (player_index < 4 && recordclips[player_index].getClip() == NULL)
    {
      device->updateLine(1, "! EXTMEM alloc fail!");
      device->refreshDisplay(true);
    }
    else if (player_index < 4)
    {
      load_sd_sample(player_index);
    }
    else
    {
      device->updateLine(1, "! Sample ready    !");
      device->refreshDisplay(true);
    }
    settings.getData().player_index = player_index;
    settings.save();
    break;
  }
}

/** CVs handlers */
void onCV(byte inputIndex, unsigned int value, int diffToPrevious)
{
  Serial.print("CV : ");
  Serial.println(inputIndex);
  switch (inputIndex)
  {
  case 0:
    playclip1.setSpeed(constrain(speedMin1 + (1.0f - value / 1024.0f) * (5.0f - speedMin1), speedMin1, 5.0f));
    break;

  case 1:
    playclip2.setSpeed(constrain(speedMin2 + (1.0f - value / 1024.0f) * (5.0f - speedMin2), speedMin2, 5.0f));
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
void OnNoteOff(byte channel, byte note, byte velocity)
{
#ifdef DEBUG
  String line = "MIDI " + String(channel) + " : " + String(note);
  device->updateLine(2, line);
  Serial.println(line);
#endif
}

void OnNoteOn(byte channel, byte note, byte velocity)
{
  switch (note)
  {
  case 0:
    if(editableBank[0][0] != '\0')
      playclip1.play();
    break;

  case 1:
    if(editableBank[1][0] != '\0')
      playclip2.play();
    break;

  case 2:
    if(editableBank[2][0] != '\0')
      playclip3.play();
    break;

  case 3:
    if(editableBank[3][0] != '\0')
      playclip4.play();
    break;

  case 4:
    if(editableBank[4][0] != '\0')
      playsdwavs[0].play(editableBank[4]);
    break;

  case 5:
    if(editableBank[5][0] != '\0')
      playsdwavs[1].play(editableBank[5]);
    break;

  case 6:
    if(editableBank[6][0] != '\0')
      playsdwavs[2].play(editableBank[6]);
    break;

  case 7:
    if(editableBank[7][0] != '\0')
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
void updateLoadingAnimation()
{
  if (!loadingAnimation.active || loadingClipIndex < 0)
    return;

  // Check if sample loading is complete
  if (!inputwavs[loadingClipIndex].isPlaying())
  {
    recordclips[loadingClipIndex].stopRecording();

    // Check if sample was recorded correctly
    if (recordclips[loadingClipIndex].getClip() != NULL && recordclips[loadingClipIndex].getClipLength() >= 10)
    {
      // Set the clip for the corresponding player
      switch (loadingClipIndex)
      {
      case 0:
        playclip1.noteOff();
        playclip1.setClip(recordclips[loadingClipIndex].getClip(), recordclips[loadingClipIndex].getClipLength());
        break;
      case 1:
        playclip2.noteOff();
        playclip2.setClip(recordclips[loadingClipIndex].getClip(), recordclips[loadingClipIndex].getClipLength());
        break;
      case 2:
        playclip3.noteOff();
        playclip3.setClip(recordclips[loadingClipIndex].getClip(), recordclips[loadingClipIndex].getClipLength());
        break;
      case 3:
        playclip4.noteOff();
        playclip4.setClip(recordclips[loadingClipIndex].getClip(), recordclips[loadingClipIndex].getClipLength());
        break;
      }
      sampleLoadSuccess = true;
      sampleLoadSuccessTimer = 0;
    }
    else
    {
      lcd.setCursor(0, 0);
      lcd.print("!Fail to load sample!");
    }

    loadingAnimation.active = false;
    loadingClipIndex = -1;
    device->refreshDisplay(true);
    return;
  }

  // Advance loading animation one character per 50ms
  if (loadingAnimation.lastUpdate >= 50)
  {
    loadingAnimation.lastUpdate = 0;
    loadingAnimation.charIndex++;

    // Draw one character of the loading message
    lcd.setCursor(loadingAnimation.charIndex, 0);
    if (loadingAnimation.charIndex < (int)strlen(loadingMessage))
    {
      lcd.print(loadingMessage[loadingAnimation.charIndex]);
    }
    else
    {
      // Animation complete, reset to start
      loadingAnimation.charIndex = 0;
      lcd.setCursor(0, 0);
      lcd.print("                "); // Clear line
      lcd.setCursor(0, 0);
      lcd.print(loadingMessage);
    }

    // Draw progress indicator on line 1
    lcd.setCursor(loadingAnimation.charIndex, 1);
    lcd.print("=");
    if (loadingAnimation.charIndex < (int)strlen(loadingMessage))
    {
      lcd.setCursor(loadingAnimation.charIndex + 1, 1);
      lcd.print(">");
    }
  }
}

/** Custom display refresh */
void customDisplayRefresh()
{
  // Handle sample load success message timeout
  if (sampleLoadSuccess && sampleLoadSuccessTimer >= 500)
  {
    sampleLoadSuccess = false;
    lcd.setCursor(0, 0);
    lcd.print("!  Sample loaded  !");
  }

  // Update loading animation if active
  updateLoadingAnimation();

  // Force redraw: refreshDisplay() overwrites column 19 via writeLineToLCD,
  // which would be skipped by write_special_char()'s duplicate-write guard.
  last_special_char_value = -1;
  write_special_char(enc0_value, inverted);
}

/**
 * Recursively lists all directories and files within a given directory.
 *
 * @param dir The directory to list.
 *
 * @throws ErrorType If there is an error accessing the directory.
 */
void listDirectories(File dir)
{
  while (true)
  {
    File entry = dir.openNextFile();
    if (!entry)
    {
      // no more files
      directoriesList[numDirectory].numberFile = numFile;
      break;
    }
    if (entry.isDirectory())
    {
      directoriesList[numDirectory].directory = String(entry.name());
      numFile = 0;
      Serial.print(entry.name());
      Serial.println("/");
      listDirectories(entry);
      numDirectory++;
    }
    else
    {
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
void initSpBanks()
{
  if (hasSD)
  {
    // Open file for reading
    File root = SD.open(sampleplayerBaseDir);
    listDirectories(root);

    Serial.println(numDirectory);
    totalDirectories = numDirectory;
    for (int i = 0; i < numDirectory; i++)
    {
      Serial.print(directoriesList[i].directory);
      Serial.print(" -> ");
      Serial.println(directoriesList[i].numberFile);
      for (int j = 0; j < directoriesList[i].numberFile; j++)
      {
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
void initSpAudioObjects()
{
  // Set mixers gain
  AudioNoInterrupts();
  for (int i = 0; i < 4; i++)
  {
    samplemixL.gain(i, 0.5);
    samplemixR.gain(i, 0.5);
    samplemixExtraL.gain(i, 0.5);
    samplemixExtraR.gain(i, 0.5);
  }

  for (int i = 0; i < 8; i++)
  {
    amplifiers[i].gain(5);
    playerVolume[i] = 5;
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
void initSpHandlers()
{
  device->setHandleRisingTrigger(0, sampleclear);
  device->setHandleRisingTrigger(1, sampleclear);
  device->setHandleFallingTrigger(0, sampleplay);
  device->setHandleFallingTrigger(1, sampleplay);

  device->setHandlePress(0, simplePressHandler0);
  device->setHandleDoublePress(0, doublePressHandler0);
  device->setHandlePress(1, simplePressHandler1);
  device->setHandleDoublePress(1, doublePressHandler1);

  device->setHandleEncoderChange(0, encoderHandler0);
  device->setHandleEncoderChange(1, encoderHandler1);

  device->updateEncodeursMaxValue(0, NB_PLAYERS - 1);
  device->updateEncodeursValue(0, 0);
  device->updateEncodeursMaxValue(1, totalDirectories - 1);
  device->updateEncodeursValue(1, numDirectory);

  device->setHandleMuxControlChange(SLIDE1, setStart1);
  device->setHandleMuxControlChange(SLIDE2, setEnd1);
  device->setHandleMuxControlChange(SLIDE3, setSpeed1);
  device->setHandleMuxControlChange(SLIDE4, setLoopStartPoint1);
  device->setHandleMuxControlChange(SLIDE5, setStart2);
  device->setHandleMuxControlChange(SLIDE6, setEnd2);
  device->setHandleMuxControlChange(SLIDE7, setSpeed2);
  device->setHandleMuxControlChange(SLIDE8, setLoopStartPoint2);

  device->setHandleMuxControlChange(POT1, setPan1);
  device->setHandleMuxControlChange(POT2, setPan2);

  device->setHandleCVChange(0, onCV);
  device->setHandleCVChange(1, onCV);
  device->setHandleCVChange(2, onCV);
  device->setHandleCVChange(3, onCV);

  device->setHandleSwitchChange(0, setLoop1);

  device->setCustomDisplayRefresh(customDisplayRefresh);
  device->updateLine(1, directoriesList[numDirectory].directory);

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
void setupSampleplayer()
{
  initSpBanks();
  initSpAudioObjects();
  initSpHandlers();
  device->refreshDisplay();
}

#endif