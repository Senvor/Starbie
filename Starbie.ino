/*
  Starbie: a tiny motion-controlled digital pet

  This is intentionally one file. Open this .ino file in Arduino IDE, edit
  the BEGINNER SETTINGS section, and upload it to a Seeed XIAO ESP32-C3.

  Install these libraries with Sketch > Include Library > Manage Libraries:
    - Adafruit GFX Library
    - Adafruit SSD1306
    - DHT sensor library
  Arduino IDE will offer to install their dependencies too. Click Install All.
*/

#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <Preferences.h>
#include <math.h>

// =========================== BEGINNER SETTINGS ===========================
// Everything most builders will want to customize is in this one section.

// --- Your board's pins ----------------------------------------------------
// These are ESP32-C3 GPIO numbers, with the XIAO pin labels beside them.
const int I2C_SDA_PIN = 7;       // XIAO D5: OLED + MPU6050 SDA
const int I2C_SCL_PIN = 6;       // XIAO D4: OLED + MPU6050 SCL
const int DHT_PIN = 3;           // XIAO D1: DHT11 data
const int BUTTON_ONE_PIN = 4;    // XIAO D2: opens/confirms the radial menu
const int BUTTON_TWO_PIN = 5;    // XIAO D3: shows/hides stats
const int LED_RED_PIN = 2;       // XIAO D0
const int LED_GREEN_PIN = 21;    // XIAO D6
const int LED_BLUE_PIN = 20;     // XIAO D7

// Set this to false if your submission does not have a DHT11.
const bool USE_DHT11 = true;

// Most parts use these addresses. Only change them if an I2C scanner says
// your part is different (common OLED alternative: 0x3D).
const uint8_t OLED_ADDRESS = 0x3C;
// The MPU6050 needs no setting: both of its addresses (0x68, 0x69) are tried.

// --- Starting stats -------------------------------------------------------
// Stats are 0 to 100. They only change when you select an action or shake
// Starbie; nothing slowly drains while it sits on your desk.
const int STARTING_JOY = 70;
const int STARTING_ENERGY = 75;
const int STARTING_FULLNESS = 65;

// Set true, upload once, then set it back to false if you want a fresh pet.
const bool RESET_SAVED_PET_ON_BOOT = false;

// --- Radial menu ----------------------------------------------------------
// These four actions appear at TOP, RIGHT, BOTTOM, then LEFT in the menu.
// The last word controls the matching little visual reaction.
enum PetReaction {
  NAP_REACTION,
  JUMP_REACTION,
  HEART_REACTION,
  RUN_REACTION,
};

struct MenuItem {
  const char *label;
  int joyChange;
  int energyChange;
  int fullnessChange;
  PetReaction reaction;
};

const MenuItem MENU_ITEMS[] = {
  {"NAP",   1,  18, -4, NAP_REACTION},   // top: sleep and emit Zs
  {"PLAY", 12, -9, -5, RUN_REACTION},    // right: two fast laps + hearts
  {"FEED",  3,  2,  18, JUMP_REACTION},  // bottom: wiggle and jump
  {"PET",   7,  0,  0, HEART_REACTION},  // left: jump and emit hearts
};
const int MENU_ITEM_COUNT = sizeof(MENU_ITEMS) / sizeof(MENU_ITEMS[0]);

// --- Movement feel --------------------------------------------------------
// Bigger MENU_TILT_LIMIT makes the menu ball move less.
const float MENU_TILT_LIMIT = 6.0f;

// MPU6050 orientation: change these settings instead of rewiring your board.
// 1. If the sensor is turned 90 degrees, set SWAP_MPU_AXES to true.
// 2. If a direction feels backwards, change that direction from 1.0f to -1.0f.
const bool SWAP_MPU_AXES = false;
const float MENU_X_DIRECTION = 1.0f;
const float MENU_Y_DIRECTION = 1.0f;

// Which way up the picture is drawn: 0 is normal, 2 is turned upside down.
// Starbie's OLED is soldered with its pins at the bottom, so it needs 2.
const uint8_t SCREEN_ROTATION = 2;

// A small dead zone makes the ball rest in the center until the board is tilted.
const float MENU_CENTER_DEADZONE = 0.8f;
const float SHAKE_THRESHOLD = 7.0f;

// Shake is the only movement that has an effect outside the radial menu.
const int SHAKE_JOY_CHANGE = 5;
const int SHAKE_ENERGY_CHANGE = -2;
const int SHAKE_FULLNESS_CHANGE = -1;

// --- Buttons, levels, and the Star Catch game -----------------------------
const uint16_t BUTTON_HOLD_MS = 700;      // Hold this long for the second action.
const int XP_PER_LEVEL = 25;
const int XP_PER_ACTION = 2;
const int GAME_LIVES = 3;
const float GAME_START_SPEED = 0.9f;      // Pixels per frame. Bigger is harder.
const float GAME_SPEED_PER_STAR = 0.05f;
const float GAME_MAX_SPEED = 3.0f;
const int GAME_MAX_JOY_REWARD = 20;
const int GAME_ENERGY_COST = -5;

// When NEEDS is ON in the settings, every stat drops by 1 this often.
const uint32_t NEEDS_INTERVAL_MS = 5UL * 60UL * 1000UL;

// --- Your pet's bitmap and animation -------------------------------------
// This is a 32 by 32, one-bit drawing of Starbie.
// You can replace it with your own art later; keep these size values matched
// to the sprite array you paste in.
const int PET_SPRITE_WIDTH = 32;
const int PET_SPRITE_HEIGHT = 32;

// The pet wanders unless it is asleep. A non-nap action does a tiny shake,
// then a jump, except PLAY which runs two fast laps.
const uint16_t PET_WALK_PIXEL_MS = 70;
const uint16_t PET_PRE_JUMP_MS = 230;
const uint16_t PET_JUMP_MS = 430;
const int PET_JUMP_HEIGHT = 16;
const uint32_t NAP_DURATION_MS = 48000;  // 48 seconds: four times the old nap.
const uint16_t HEARTS_DURATION_MS = 1600;
const uint16_t PLAY_LAP_MS = 800;
const uint8_t PLAY_LAP_COUNT = 2;

// Each byte stores eight pixels, left to right. This is only the body, the ear
// and the flower. The eyes, mouth and feet are drawn by drawPetFace() and
// drawPetFeet() further down, so that Starbie can blink, smile and walk.
const uint8_t PROGMEM PET_SPRITE[] = {
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x03, 0x80,
  0x03, 0xc0, 0x07, 0xc0,
  0x07, 0xe0, 0x07, 0xc0,
  0x0e, 0x70, 0x3f, 0xf8,
  0x1c, 0x38, 0x7f, 0xfc,
  0x18, 0x18, 0x7e, 0x7c,
  0x18, 0x1f, 0xfe, 0x7c,
  0x18, 0x7f, 0xbf, 0xf8,
  0x1d, 0xf0, 0x1f, 0xf0,
  0x0f, 0xc0, 0x1f, 0xf0,
  0x07, 0x00, 0x1f, 0xf0,
  0x0e, 0x00, 0x0e, 0xe0,
  0x1c, 0x00, 0x00, 0x38,
  0x18, 0x00, 0x00, 0x18,
  0x18, 0x00, 0x00, 0x18,
  0x30, 0x00, 0x00, 0x0c,
  0x30, 0x00, 0x00, 0x0c,
  0x30, 0x00, 0x00, 0x0c,
  0x30, 0x00, 0x00, 0x0c,
  0x30, 0x00, 0x00, 0x0c,
  0x18, 0x00, 0x00, 0x18,
  0x18, 0x00, 0x00, 0x18,
  0x1c, 0x00, 0x00, 0x38,
  0x0e, 0x00, 0x00, 0x70,
  0x07, 0x00, 0x00, 0xe0,
  0x03, 0xc0, 0x03, 0xc0,
  0x01, 0xf0, 0x0f, 0x80,
  0x00, 0x7f, 0xfe, 0x00,
  0x00, 0x0f, 0xf0, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
};
// ===========================================================================
// You can read below without needing to understand every line. The rest of
// the sketch handles buttons, sensors, drawing, and saving automatically.

const int SCREEN_WIDTH = 128;
const int SCREEN_HEIGHT = 64;
const int MENU_CENTER_X = 64;
const int MENU_CENTER_Y = 32;
const int MENU_ITEM_X[] = {64, 108, 64, 20};
const int MENU_ITEM_Y[] = {12, 32, 53, 32};
const int MENU_BALL_X_RANGE = 37;
const int MENU_BALL_Y_RANGE = 22;
const uint16_t BUTTON_DEBOUNCE_MS = 30;
const uint16_t MPU_READ_INTERVAL_MS = 30;
const uint16_t MPU_RETRY_INTERVAL_MS = 2000;
const uint8_t MPU_MAX_FAILED_READS = 5;
const float MPU_COUNTS_PER_G = 4096.0f;  // At the plus or minus 8 g range.
const uint16_t DHT_READ_INTERVAL_MS = 2200;
const uint16_t SHAKE_COOLDOWN_MS = 650;
const float STANDARD_GRAVITY = 9.80665f;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
DHT dht(DHT_PIN, DHT11);
Preferences preferences;

struct PetState {
  int joy;
  int energy;
  int fullness;
};

struct ButtonState {
  int pin;
  bool stableState;
  bool lastRawState;
  uint32_t lastChangedAt;
  uint32_t pressedAt;
  bool handled;  // True once this press has already done something.
};

enum ButtonEvent {
  NO_EVENT,
  TAP_EVENT,
  HOLD_EVENT,
};

enum View {
  PET_VIEW,
  MENU_VIEW,
  STATS_VIEW,
  LEVEL_VIEW,
  GAME_VIEW,
  SETTINGS_VIEW,
};

// Every setting is a small number that picks one of the choices below.
struct Settings {
  uint8_t brightness;
  uint8_t autoSleep;
  uint8_t needs;
  uint8_t moodLight;
};

const int SETTING_COUNT = 4;
const char *const SETTING_NAMES[SETTING_COUNT] = {"BRIGHT", "SLEEP", "NEEDS", "LIGHT"};
const char *const BRIGHTNESS_NAMES[] = {"LOW", "MID", "MAX"};
const uint8_t BRIGHTNESS_VALUES[] = {1, 80, 207};
const char *const SLEEP_NAMES[] = {"OFF", "1 MIN", "5 MIN"};
const uint32_t SLEEP_TIMES_MS[] = {0, 60000UL, 300000UL};
const char *const ON_OFF_NAMES[] = {"OFF", "ON"};

PetState pet = {STARTING_JOY, STARTING_ENERGY, STARTING_FULLNESS};
ButtonState buttonOne = {BUTTON_ONE_PIN, HIGH, HIGH, 0, 0, true};
ButtonState buttonTwo = {BUTTON_TWO_PIN, HIGH, HIGH, 0, 0, true};
View currentView = PET_VIEW;

bool mpuFound = false;
uint8_t mpuAddress = 0;
uint8_t mpuFailedReads = 0;
uint32_t lastMpuSearchAt = 0;
bool dhtFound = false;
float accelerationX = 0.0f;
float accelerationY = 0.0f;
float accelerationZ = STANDARD_GRAVITY;
float temperatureC = NAN;
float humidity = NAN;
float menuBallX = MENU_CENTER_X;
float menuBallY = MENU_CENTER_Y;
float menuCenterAccelerationX = 0.0f;
float menuCenterAccelerationY = 0.0f;
int selectedMenuItem = -1;
uint32_t lastMpuReadAt = 0;
uint32_t lastDhtReadAt = 0;
uint32_t lastShakeAt = 0;
uint32_t shakeAnimationEndsAt = 0;
uint32_t petJumpStartedAt = 0;
uint32_t nappingUntil = 0;
uint32_t heartAnimationEndsAt = 0;
uint32_t playRunStartedAt = 0;
int nappingPetX = 0;
int lastPetX = 0;
int petFacing = 1;  // 1 looks right, -1 looks left.

Settings settings = {2, 2, 0, 1};  // MAX brightness, 5 min sleep, no needs, light on
int selectedSetting = 0;
int xp = 0;
int bestScore = 0;
uint32_t levelUpEndsAt = 0;
uint32_t lastNeedsAt = 0;
bool screenAsleep = false;
uint32_t lastActivityAt = 0;
float restingX = 0.0f;
float restingY = 0.0f;
float restingZ = STANDARD_GRAVITY;

int gameScore = 0;
int gameLives = 0;
bool gameOver = false;
bool newBest = false;
float basketX = SCREEN_WIDTH / 2;
float starX = SCREEN_WIDTH / 2;
float starY = 0.0f;
const int BASKET_WIDTH = 24;
const int BASKET_Y = 58;

int petWalkingX(uint32_t now);

int keepInRange(int value, int smallest, int largest) {
  return constrain(value, smallest, largest);
}

void changePet(int joyChange, int energyChange, int fullnessChange) {
  pet.joy = keepInRange(pet.joy + joyChange, 0, 100);
  pet.energy = keepInRange(pet.energy + energyChange, 0, 100);
  pet.fullness = keepInRange(pet.fullness + fullnessChange, 0, 100);
}

int petLevel() {
  return 1 + xp / XP_PER_LEVEL;
}

void addXp(int amount) {
  const int oldLevel = petLevel();
  xp += amount;
  if (petLevel() > oldLevel) {
    levelUpEndsAt = millis() + 2200;
  }
}

void loadPet() {
  preferences.begin("starbie", false);
  if (RESET_SAVED_PET_ON_BOOT) {
    preferences.clear();
  }
  pet.joy = preferences.getInt("joy", STARTING_JOY);
  pet.energy = preferences.getInt("energy", STARTING_ENERGY);
  pet.fullness = preferences.getInt("full", STARTING_FULLNESS);
  xp = max(0, static_cast<int>(preferences.getInt("xp", 0)));
  bestScore = preferences.getInt("best", 0);
  // constrain() keeps a damaged save from ever pointing outside the lists.
  settings.brightness = constrain(static_cast<int>(preferences.getInt("bright", 2)), 0, 2);
  settings.autoSleep = constrain(static_cast<int>(preferences.getInt("sleep", 2)), 0, 2);
  settings.needs = constrain(static_cast<int>(preferences.getInt("needs", 0)), 0, 1);
  settings.moodLight = constrain(static_cast<int>(preferences.getInt("light", 1)), 0, 1);
}

void saveSettings() {
  preferences.putInt("bright", settings.brightness);
  preferences.putInt("sleep", settings.autoSleep);
  preferences.putInt("needs", settings.needs);
  preferences.putInt("light", settings.moodLight);
}

void applyBrightness() {
  display.ssd1306_command(SSD1306_SETCONTRAST);
  display.ssd1306_command(BRIGHTNESS_VALUES[settings.brightness]);
}

void savePet() {
  preferences.putInt("joy", pet.joy);
  preferences.putInt("energy", pet.energy);
  preferences.putInt("full", pet.fullness);
  preferences.putInt("xp", xp);
  preferences.putInt("best", bestScore);
}

void setUpButton(ButtonState &button) {
  pinMode(button.pin, INPUT_PULLUP);
  button.stableState = digitalRead(button.pin);
  button.lastRawState = button.stableState;
  button.lastChangedAt = millis();
  button.pressedAt = millis();
  button.handled = true;  // Ignore a button that is already down at power-on.
}

// A quick press gives one TAP when you let go. A long press gives one HOLD
// while the button is still down, and then no TAP afterwards.
ButtonEvent readButton(ButtonState &button) {
  const bool rawState = digitalRead(button.pin);
  const uint32_t now = millis();

  if (rawState != button.lastRawState) {
    button.lastRawState = rawState;
    button.lastChangedAt = now;
  }

  if (rawState != button.stableState &&
      now - button.lastChangedAt >= BUTTON_DEBOUNCE_MS) {
    button.stableState = rawState;
    if (button.stableState == LOW) {
      button.pressedAt = now;
      button.handled = false;
    } else if (!button.handled) {
      button.handled = true;
      return TAP_EVENT;
    }
  }

  if (button.stableState == LOW && !button.handled &&
      now - button.pressedAt >= BUTTON_HOLD_MS) {
    button.handled = true;
    return HOLD_EVENT;
  }
  return NO_EVENT;
}

// This RGB LED has its common anode connected to 3.3V.
// Therefore, LOW turns a colour ON and HIGH turns it OFF.
void setRgbLed(bool redOn, bool greenOn, bool blueOn) {
  digitalWrite(LED_RED_PIN, redOn ? LOW : HIGH);
  digitalWrite(LED_GREEN_PIN, greenOn ? LOW : HIGH);
  digitalWrite(LED_BLUE_PIN, blueOn ? LOW : HIGH);
}

void updateRgbLed() {
  if (screenAsleep || !settings.moodLight) {
    setRgbLed(false, false, false);
  } else if (pet.fullness <= 25) {
    setRgbLed(true, true, false);   // Yellow: hungry
  } else if (pet.energy <= 25) {
    setRgbLed(false, false, true);  // Blue: tired
  } else if (pet.joy <= 25) {
    setRgbLed(true, false, false);  // Red: needs play
  } else {
    setRgbLed(false, true, false);  // Green: happy
  }
}

// Starbie talks to the motion sensor directly instead of using a library.
// Many GY-521 boards carry a compatible chip with a different ID number, and
// libraries that check the ID refuse to use those.
bool writeMpuRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(mpuAddress);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool readMpuRegisters(uint8_t reg, uint8_t *data, uint8_t count) {
  Wire.beginTransmission(mpuAddress);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }
  if (Wire.requestFrom(mpuAddress, static_cast<size_t>(count)) != count) {
    return false;
  }
  for (uint8_t i = 0; i < count; i++) {
    data[i] = Wire.read();
  }
  return true;
}

void findMpu() {
  lastMpuSearchAt = millis();
  mpuFound = false;
  const uint8_t addresses[] = {0x68, 0x69};
  for (uint8_t address : addresses) {
    mpuAddress = address;
    if (!writeMpuRegister(0x6B, 0x00)) {  // Wake the sensor up.
      continue;
    }
    delay(10);
    writeMpuRegister(0x1A, 0x04);  // Smooth out small vibrations.
    writeMpuRegister(0x1C, 0x10);  // Measure up to plus or minus 8 g.
    uint8_t chipId = 0;
    readMpuRegisters(0x75, &chipId, 1);
    Serial.printf("Motion sensor at 0x%02X, chip ID 0x%02X\n", address, chipId);
    mpuFound = true;
    mpuFailedReads = 0;
    return;
  }
  Serial.println("No motion sensor on 0x68 or 0x69. Check VCC, GND, SDA and SCL.");
}

void updateMpu() {
  if (!mpuFound) {
    if (millis() - lastMpuSearchAt >= MPU_RETRY_INTERVAL_MS) {
      findMpu();
    }
    return;
  }
  if (millis() - lastMpuReadAt < MPU_READ_INTERVAL_MS) {
    return;
  }
  lastMpuReadAt = millis();

  uint8_t data[6];
  bool readWorked = readMpuRegisters(0x3B, data, sizeof(data));
  if (readWorked) {
    const int16_t rawX = static_cast<int16_t>((data[0] << 8) | data[1]);
    const int16_t rawY = static_cast<int16_t>((data[2] << 8) | data[3]);
    const int16_t rawZ = static_cast<int16_t>((data[4] << 8) | data[5]);
    // Gravity is always there, so three zeros mean the sensor is asleep.
    readWorked = rawX != 0 || rawY != 0 || rawZ != 0;
    if (readWorked) {
      accelerationX = rawX / MPU_COUNTS_PER_G * STANDARD_GRAVITY;
      accelerationY = rawY / MPU_COUNTS_PER_G * STANDARD_GRAVITY;
      accelerationZ = rawZ / MPU_COUNTS_PER_G * STANDARD_GRAVITY;
    }
  }
  if (readWorked) {
    mpuFailedReads = 0;
  } else if (++mpuFailedReads >= MPU_MAX_FAILED_READS) {
    findMpu();  // It reset or came loose. Set it up again.
  }
}

void updateDht() {
  if (!dhtFound || millis() - lastDhtReadAt < DHT_READ_INTERVAL_MS) {
    return;
  }
  lastDhtReadAt = millis();

  const float newHumidity = dht.readHumidity();
  const float newTemperatureC = dht.readTemperature();
  if (!isnan(newHumidity)) {
    humidity = newHumidity;
  }
  if (!isnan(newTemperatureC)) {
    temperatureC = newTemperatureC;
  }
}

int petWalkingX(uint32_t now) {
  const int farthestX = SCREEN_WIDTH - PET_SPRITE_WIDTH;
  const uint32_t roundTrip = static_cast<uint32_t>(farthestX) * 2;
  const uint32_t step = (now / PET_WALK_PIXEL_MS) % roundTrip;
  return step <= farthestX ? step : roundTrip - step;
}

uint32_t playRunDuration() {
  return static_cast<uint32_t>(PLAY_LAP_MS) * PLAY_LAP_COUNT;
}

bool isNapping() {
  return nappingUntil != 0 && millis() < nappingUntil;
}

bool isPlaying() {
  return playRunStartedAt != 0 && millis() - playRunStartedAt < playRunDuration();
}

int playRunX(uint32_t now) {
  const int farthestX = SCREEN_WIDTH - PET_SPRITE_WIDTH;
  const uint32_t lapAge = (now - playRunStartedAt) % PLAY_LAP_MS;
  const float progress = static_cast<float>(lapAge) / PLAY_LAP_MS;
  return progress < 0.5f ? static_cast<int>(progress * 2.0f * farthestX)
                         : static_cast<int>((1.0f - progress) * 2.0f * farthestX);
}

void updatePetTimers() {
  if (nappingUntil != 0 && !isNapping()) {
    nappingUntil = 0;  // The pet wakes naturally when its nap time is over.
  }
  if (playRunStartedAt != 0 && !isPlaying()) {
    playRunStartedAt = 0;  // PLAY is exactly two left-to-right-to-left laps.
  }
}

// While the menu is open, the MPU6050 acts like a tiny air mouse. The position
// at the instant Button 1 opens the menu becomes the center for that menu use.
// Turns the raw sensor reading into "right" (+x) and "down" (+y) on the screen.
void readTilt(float &xTilt, float &yTilt) {
  xTilt = accelerationX - menuCenterAccelerationX;
  yTilt = accelerationY - menuCenterAccelerationY;
  if (SWAP_MPU_AXES) {
    const float oldXTilt = xTilt;
    xTilt = yTilt;
    yTilt = oldXTilt;
  }
  xTilt = constrain(xTilt * MENU_X_DIRECTION, -MENU_TILT_LIMIT, MENU_TILT_LIMIT);
  yTilt = constrain(yTilt * MENU_Y_DIRECTION, -MENU_TILT_LIMIT, MENU_TILT_LIMIT);
}

void updateMenuBall() {
  float xTilt;
  float yTilt;
  readTilt(xTilt, yTilt);
  const float targetX = MENU_CENTER_X + (xTilt / MENU_TILT_LIMIT) * MENU_BALL_X_RANGE;
  const float targetY = MENU_CENTER_Y + (yTilt / MENU_TILT_LIMIT) * MENU_BALL_Y_RANGE;

  // This small amount of smoothing makes the ball feel less jittery.
  menuBallX += (targetX - menuBallX) * 0.20f;
  menuBallY += (targetY - menuBallY) * 0.20f;

  // The menu has four full sectors, not four tiny targets. Any tilt direction
  // past the center dead zone selects its matching top/right/bottom/left action.
  if (fabsf(xTilt) < MENU_CENTER_DEADZONE && fabsf(yTilt) < MENU_CENTER_DEADZONE) {
    selectedMenuItem = -1;
  } else if (fabsf(xTilt) > fabsf(yTilt)) {
    selectedMenuItem = xTilt > 0.0f ? 1 : 3;  // right or left
  } else {
    selectedMenuItem = yTilt > 0.0f ? 2 : 0;  // bottom or top
  }
}

void checkForShake() {
  if (!mpuFound || currentView != PET_VIEW) {
    return;
  }

  const float magnitude = sqrtf(accelerationX * accelerationX +
                                accelerationY * accelerationY +
                                accelerationZ * accelerationZ);
  const uint32_t now = millis();
  if (fabsf(magnitude - STANDARD_GRAVITY) >= SHAKE_THRESHOLD &&
      now - lastShakeAt >= SHAKE_COOLDOWN_MS) {
    lastShakeAt = now;
    lastActivityAt = now;
    nappingUntil = 0;  // A shake wakes a sleeping pet right away.
    shakeAnimationEndsAt = now + 350;
    changePet(SHAKE_JOY_CHANGE, SHAKE_ENERGY_CHANGE, SHAKE_FULLNESS_CHANGE);
    savePet();
  }
}

void openMenu() {
  currentView = MENU_VIEW;
  selectedMenuItem = -1;
  menuBallX = MENU_CENTER_X;
  menuBallY = MENU_CENTER_Y;
  // Calibrate here so every menu starts from however the builder is holding it.
  menuCenterAccelerationX = accelerationX;
  menuCenterAccelerationY = accelerationY;
}

void chooseMenuItem() {
  if (selectedMenuItem == -1) {
    return;  // Keep the menu open until the ball reaches a choice.
  }

  const MenuItem &item = MENU_ITEMS[selectedMenuItem];
  changePet(item.joyChange, item.energyChange, item.fullnessChange);
  addXp(XP_PER_ACTION);
  savePet();
  const uint32_t now = millis();
  nappingUntil = 0;
  heartAnimationEndsAt = 0;
  playRunStartedAt = 0;

  if (item.reaction == NAP_REACTION) {
    petJumpStartedAt = 0;
    nappingPetX = petWalkingX(now);
    nappingUntil = now + NAP_DURATION_MS;
  } else if (item.reaction == RUN_REACTION) {
    petJumpStartedAt = 0;
    playRunStartedAt = now;
    heartAnimationEndsAt = now + playRunDuration();
  } else {
    // A confirmed action gets a little anticipation shake before the jump.
    petJumpStartedAt = now;
    if (item.reaction == HEART_REACTION) {
      heartAnimationEndsAt = now + HEARTS_DURATION_MS;
    }
  }
  currentView = PET_VIEW;
}

void dropNewStar() {
  starX = random(8, SCREEN_WIDTH - 8);
  starY = 10.0f;
}

void startGame() {
  currentView = GAME_VIEW;
  gameScore = 0;
  gameLives = GAME_LIVES;
  gameOver = false;
  newBest = false;
  basketX = SCREEN_WIDTH / 2;
  nappingUntil = 0;  // Playing wakes a sleeping pet.
  menuCenterAccelerationX = accelerationX;
  menuCenterAccelerationY = accelerationY;
  dropNewStar();
}

// The reward is given once, only when a round really finishes.
void finishGame() {
  gameOver = true;
  newBest = gameScore > bestScore;
  if (newBest) {
    bestScore = gameScore;
  }
  if (gameScore > 0) {
    changePet(min(gameScore, GAME_MAX_JOY_REWARD), GAME_ENERGY_COST, 0);
    addXp(gameScore);
  }
  savePet();
}

void updateGame() {
  if (gameOver) {
    return;
  }
  lastActivityAt = millis();

  float xTilt;
  float yTilt;
  readTilt(xTilt, yTilt);
  const float targetX = SCREEN_WIDTH / 2 + (xTilt / MENU_TILT_LIMIT) * SCREEN_WIDTH * 0.75f;
  basketX += (targetX - basketX) * 0.35f;
  basketX = constrain(basketX, BASKET_WIDTH / 2.0f, SCREEN_WIDTH - BASKET_WIDTH / 2.0f);

  starY += min(GAME_START_SPEED + gameScore * GAME_SPEED_PER_STAR, GAME_MAX_SPEED);
  if (starY < BASKET_Y - 2) {
    return;
  }
  if (fabsf(starX - basketX) <= BASKET_WIDTH / 2.0f + 3.0f) {
    gameScore++;
  } else if (--gameLives <= 0) {
    finishGame();
    return;
  }
  dropNewStar();
}

void sleepScreen() {
  screenAsleep = true;
  currentView = PET_VIEW;
  restingX = accelerationX;
  restingY = accelerationY;
  restingZ = accelerationZ;
  display.ssd1306_command(SSD1306_DISPLAYOFF);
}

void wakeScreen() {
  screenAsleep = false;
  lastActivityAt = millis();
  display.ssd1306_command(SSD1306_DISPLAYON);
}

void updateScreenSleep() {
  if (screenAsleep) {
    // Picking Starbie up wakes it, just like pressing a button does.
    if (mpuFound && fabsf(accelerationX - restingX) + fabsf(accelerationY - restingY) +
                    fabsf(accelerationZ - restingZ) > 4.0f) {
      wakeScreen();
    }
    return;
  }
  const uint32_t sleepAfter = SLEEP_TIMES_MS[settings.autoSleep];
  if (sleepAfter != 0 && millis() - lastActivityAt >= sleepAfter) {
    sleepScreen();
  }
}

void updateNeeds() {
  const uint32_t now = millis();
  if (!settings.needs || isNapping()) {
    lastNeedsAt = now;  // No needs while switched off or asleep.
    return;
  }
  if (now - lastNeedsAt >= NEEDS_INTERVAL_MS) {
    lastNeedsAt = now;
    changePet(-1, -1, -1);
    savePet();
  }
}

void changeSelectedSetting() {
  if (selectedSetting == 0) {
    settings.brightness = (settings.brightness + 1) % 3;
    applyBrightness();
  } else if (selectedSetting == 1) {
    settings.autoSleep = (settings.autoSleep + 1) % 3;
  } else if (selectedSetting == 2) {
    settings.needs = !settings.needs;
  } else {
    settings.moodLight = !settings.moodLight;
  }
  saveSettings();
}

void handleButtonOne(ButtonEvent event) {
  if (event == HOLD_EVENT) {
    if (currentView == PET_VIEW) {
      startGame();
    }
    return;
  }
  if (currentView == MENU_VIEW) {
    chooseMenuItem();
  } else if (currentView == GAME_VIEW) {
    if (gameOver) {
      startGame();
    }
  } else if (currentView == SETTINGS_VIEW) {
    changeSelectedSetting();
  } else {
    openMenu();
  }
}

void handleButtonTwo(ButtonEvent event) {
  if (event == HOLD_EVENT) {
    if (currentView == SETTINGS_VIEW) {
      currentView = PET_VIEW;
    } else if (currentView != GAME_VIEW) {
      selectedSetting = 0;
      currentView = SETTINGS_VIEW;
    }
    return;
  }
  if (currentView == SETTINGS_VIEW) {
    selectedSetting = (selectedSetting + 1) % SETTING_COUNT;
  } else if (currentView == STATS_VIEW) {
    currentView = LEVEL_VIEW;
  } else if (currentView == LEVEL_VIEW || currentView == GAME_VIEW) {
    currentView = PET_VIEW;
  } else {
    currentView = STATS_VIEW;
  }
}

void handleButtons() {
  const ButtonEvent one = readButton(buttonOne);
  const ButtonEvent two = readButton(buttonTwo);
  const bool oneDown = buttonOne.stableState == LOW;
  const bool twoDown = buttonTwo.stableState == LOW;
  if (oneDown || twoDown || one != NO_EVENT || two != NO_EVENT) {
    lastActivityAt = millis();
  }

  if (screenAsleep) {
    if ((oneDown && !buttonOne.handled) || (twoDown && !buttonTwo.handled)) {
      wakeScreen();
      buttonOne.handled = true;  // The press that wakes Starbie does nothing else.
      buttonTwo.handled = true;
    }
    return;
  }

  // Both buttons together switch the screen off.
  if (oneDown && twoDown && !buttonOne.handled && !buttonTwo.handled) {
    buttonOne.handled = true;
    buttonTwo.handled = true;
    sleepScreen();
    return;
  }

  if (one != NO_EVENT) {
    handleButtonOne(one);
  }
  if (two != NO_EVENT) {
    handleButtonTwo(two);
  }
}

void drawSparkle(int x, int y) {
  display.drawPixel(x, y - 2, SSD1306_WHITE);
  display.drawPixel(x - 1, y - 1, SSD1306_WHITE);
  display.drawPixel(x + 1, y - 1, SSD1306_WHITE);
  display.drawPixel(x - 2, y, SSD1306_WHITE);
  display.drawPixel(x, y, SSD1306_WHITE);
  display.drawPixel(x + 2, y, SSD1306_WHITE);
  display.drawPixel(x - 1, y + 1, SSD1306_WHITE);
  display.drawPixel(x + 1, y + 1, SSD1306_WHITE);
  display.drawPixel(x, y + 2, SSD1306_WHITE);
}

void drawHeart(int x, int y) {
  // A tiny seven-pixel-wide heart that stays crisp on the OLED.
  display.fillRect(x - 2, y, 2, 2, SSD1306_WHITE);
  display.fillRect(x + 1, y, 2, 2, SSD1306_WHITE);
  display.fillRect(x - 3, y + 2, 7, 2, SSD1306_WHITE);
  display.fillRect(x - 2, y + 4, 5, 1, SSD1306_WHITE);
  display.fillRect(x - 1, y + 5, 3, 1, SSD1306_WHITE);
  display.drawPixel(x, y + 6, SSD1306_WHITE);
}

void drawHearts(uint32_t now, int petX, int petY) {
  if (now >= heartAnimationEndsAt) {
    return;
  }

  const float progress =
      1.0f - static_cast<float>(heartAnimationEndsAt - now) / HEARTS_DURATION_MS;
  const int rise = static_cast<int>(progress * 18.0f);
  drawHeart(petX + 10, petY - 3 - rise);
  drawHeart(petX + 22, petY - 9 - rise / 2);
}

void drawSleepZs(uint32_t now, int petX, int petY) {
  // The Zs float upward, then loop back down while the pet is napping.
  const int rise = static_cast<int>((now / 300UL) % 15UL);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(petX + 23, petY - 2 - rise);
  display.print("z");
  display.setCursor(petX + 28, petY - 8 - rise / 2);
  display.print("z");
}

enum PetFace {
  NORMAL_FACE,
  HAPPY_FACE,
  SLEEPING_FACE,
  SAD_FACE,
};

void drawPetEye(int x, int y, int face, bool blinking) {
  if (face == HAPPY_FACE) {          // ^
    display.drawLine(x - 2, y + 1, x, y - 1, SSD1306_WHITE);
    display.drawLine(x, y - 1, x + 2, y + 1, SSD1306_WHITE);
  } else if (face == SLEEPING_FACE) {  // closed and curved down
    display.drawPixel(x - 2, y, SSD1306_WHITE);
    display.drawFastHLine(x - 1, y + 1, 3, SSD1306_WHITE);
    display.drawPixel(x + 2, y, SSD1306_WHITE);
  } else if (blinking) {
    display.drawFastHLine(x - 1, y + 1, 3, SSD1306_WHITE);
  } else {
    display.fillRect(x - 1, y - 2, 3, 5, SSD1306_WHITE);
    display.drawPixel(x + 1, y - 1, SSD1306_BLACK);  // a tiny shine
  }
}

void drawPetFace(int petX, int petY, int face, uint32_t now) {
  const int x = petX + 15 + petFacing * 2;  // The face looks where Starbie walks.
  const int y = petY + 18;
  const bool blinking = now % 3400 < 140;
  drawPetEye(x - 5, y, face, blinking);
  drawPetEye(x + 5, y, face, blinking);
  if (face == SAD_FACE) {
    display.drawPixel(x - 1, y + 5, SSD1306_WHITE);
    display.drawPixel(x, y + 4, SSD1306_WHITE);
    display.drawPixel(x + 1, y + 5, SSD1306_WHITE);
  } else if (face == SLEEPING_FACE) {
    display.drawFastHLine(x, y + 4, 2, SSD1306_WHITE);
  } else {
    display.drawPixel(x - 2, y + 3, SSD1306_WHITE);
    display.drawPixel(x - 1, y + 4, SSD1306_WHITE);
    display.drawPixel(x, y + 3, SSD1306_WHITE);
    display.drawPixel(x + 1, y + 4, SSD1306_WHITE);
    display.drawPixel(x + 2, y + 3, SSD1306_WHITE);
  }
}

void drawPetFeet(int petX, int petY, bool walking, uint32_t now) {
  // The feet take turns lifting by one pixel while Starbie walks.
  const bool step = (now / 160) % 2 == 0;
  display.fillRoundRect(petX + 8, petY + 28 - (walking && step), 6, 4, 1, SSD1306_WHITE);
  display.fillRoundRect(petX + 18, petY + 28 - (walking && !step), 6, 4, 1, SSD1306_WHITE);
}

void drawPet() {
  display.clearDisplay();

  const uint32_t now = millis();
  int petX = isNapping() ? nappingPetX : petWalkingX(now);
  if (isPlaying()) {
    petX = playRunX(now);
  }
  int petY = SCREEN_HEIGHT - PET_SPRITE_HEIGHT;

  // The pet always wanders except during a nap; PLAY temporarily takes over.
  if (now < shakeAnimationEndsAt) {
    petX += static_cast<int>(sinf(now / 18.0f) * 3.0f);
  }

  if (!isNapping() && petJumpStartedAt != 0) {
    const uint32_t animationAge = now - petJumpStartedAt;

    if (animationAge < PET_PRE_JUMP_MS) {
      petX += static_cast<int>(sinf(now / 16.0f) * 3.0f);
    } else if (animationAge < PET_PRE_JUMP_MS + PET_JUMP_MS) {
      const float jumpProgress =
          static_cast<float>(animationAge - PET_PRE_JUMP_MS) / PET_JUMP_MS;
      petY -= static_cast<int>(sinf(jumpProgress * PI) * PET_JUMP_HEIGHT);
    } else {
      petJumpStartedAt = 0;
    }
  }

  petX = constrain(petX, 0, SCREEN_WIDTH - PET_SPRITE_WIDTH);
  if (now >= shakeAnimationEndsAt && petJumpStartedAt == 0 && petX != lastPetX) {
    petFacing = petX > lastPetX ? 1 : -1;
  }
  lastPetX = petX;

  PetFace face = NORMAL_FACE;
  if (isNapping()) {
    face = SLEEPING_FACE;
  } else if (petJumpStartedAt != 0 || now < heartAnimationEndsAt ||
             now < shakeAnimationEndsAt || now < levelUpEndsAt) {
    face = HAPPY_FACE;
  } else if (pet.fullness <= 25 || pet.energy <= 25 || pet.joy <= 25) {
    face = SAD_FACE;
  }
  display.drawBitmap(petX, petY, PET_SPRITE, PET_SPRITE_WIDTH, PET_SPRITE_HEIGHT,
                     SSD1306_WHITE);
  drawPetFace(petX, petY, face, now);
  drawPetFeet(petX, petY, !isNapping() && petJumpStartedAt == 0, now);

  if (!isNapping() && (now / 250) % 2 == 0) {
    drawSparkle(petX - 4, petY + 18);
  }

  if (isNapping()) {
    drawSleepZs(now, petX, petY);
  }
  drawHearts(now, petX, petY);

  // Starbie tells you what it needs, in the same order as the mood light.
  const char *mood = nullptr;
  if (pet.fullness <= 25) {
    mood = "hungry...";
  } else if (pet.energy <= 25) {
    mood = "sleepy...";
  } else if (pet.joy <= 25) {
    mood = "bored...";
  }
  if (now < levelUpEndsAt) {
    display.setTextSize(2);
    display.setTextColor(SSD1306_WHITE);
    const int level = petLevel();
    display.setCursor(level < 10 ? 16 : 10, 2);
    display.print("LEVEL ");
    display.print(level);
    display.print("!");
  } else if (mood != nullptr && !isNapping()) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(2, 2);
    display.print(mood);
  }
}

void drawMenuItem(int item) {
  const int boxWidth = 33;
  const int boxHeight = 12;
  const int boxX = MENU_ITEM_X[item] - boxWidth / 2;
  const int boxY = MENU_ITEM_Y[item] - boxHeight / 2;
  const bool isSelected = item == selectedMenuItem;

  if (isSelected) {
    display.fillRoundRect(boxX, boxY, boxWidth, boxHeight, 3, SSD1306_WHITE);
    display.setTextColor(SSD1306_BLACK);
  } else {
    display.drawRoundRect(boxX, boxY, boxWidth, boxHeight, 3, SSD1306_WHITE);
    display.setTextColor(SSD1306_WHITE);
  }

  display.setTextSize(1);
  const int labelLength = strlen(MENU_ITEMS[item].label);
  display.setCursor(MENU_ITEM_X[item] - labelLength * 3, MENU_ITEM_Y[item] - 3);
  display.print(MENU_ITEMS[item].label);
  display.setTextColor(SSD1306_WHITE);
}

void drawMenu() {
  display.clearDisplay();
  // The two diagonal lines divide the screen into four big selection sectors.
  display.drawLine(0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1, SSD1306_WHITE);
  display.drawLine(0, SCREEN_HEIGHT - 1, SCREEN_WIDTH - 1, 0, SSD1306_WHITE);
  for (int item = 0; item < MENU_ITEM_COUNT; item++) {
    drawMenuItem(item);
  }

  display.drawCircle(MENU_CENTER_X, MENU_CENTER_Y, 11, SSD1306_WHITE);
  display.fillCircle(static_cast<int>(menuBallX), static_cast<int>(menuBallY), 4,
                     SSD1306_WHITE);
}

void drawStatBar(int y, const char *label, int value) {
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(4, y);
  display.print(label);
  display.drawRect(48, y, 57, 8, SSD1306_WHITE);
  display.fillRect(49, y + 1, map(value, 0, 100, 0, 55), 6, SSD1306_WHITE);
  display.setCursor(109, y);
  display.print(value);
}

void drawStats() {
  display.clearDisplay();
  drawStatBar(5, "JOY", pet.joy);
  drawStatBar(20, "ENERGY", pet.energy);
  drawStatBar(35, "FULL", pet.fullness);

  display.setCursor(4, 53);
  if (!isnan(temperatureC)) {
    display.print("TEMP ");
    display.print(static_cast<int>(temperatureC));
    display.print("C");
  } else {
    display.print("TEMP --");
  }

  display.setCursor(76, 53);
  if (!isnan(humidity)) {
    display.print("H ");
    display.print(static_cast<int>(humidity));
    display.print("%");
  } else {
    display.print("H --");
  }
}

void drawLevel() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(4, 4);
  display.print("LEVEL ");
  display.print(petLevel());
  display.setTextSize(1);
  display.drawRect(4, 26, 120, 8, SSD1306_WHITE);
  display.fillRect(5, 27, map(xp % XP_PER_LEVEL, 0, XP_PER_LEVEL, 0, 118), 6, SSD1306_WHITE);
  display.setCursor(4, 39);
  display.print("XP ");
  display.print(xp % XP_PER_LEVEL);
  display.print("/");
  display.print(XP_PER_LEVEL);
  display.setCursor(4, 53);
  display.print("BEST CATCH ");
  display.print(bestScore);
}

void drawGame() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  if (gameOver) {
    display.setTextSize(2);
    display.setCursor(10, 2);
    display.print("GAME OVER");
    display.setTextSize(1);
    display.setCursor(10, 24);
    display.print("STARS ");
    display.print(gameScore);
    display.setCursor(70, 24);
    if (newBest) {
      display.print("NEW BEST!");
    } else {
      display.print("BEST ");
      display.print(bestScore);
    }
    display.setCursor(10, 42);
    display.print("1: AGAIN");
    display.setCursor(10, 53);
    display.print("2: BACK");
    return;
  }

  display.setTextSize(1);
  display.setCursor(0, 0);
  display.print(gameScore);
  for (int life = 0; life < gameLives; life++) {
    drawHeart(SCREEN_WIDTH - 5 - life * 10, 0);
  }
  if (!mpuFound) {
    display.setCursor(22, 28);
    display.print("NO TILT SENSOR");
    display.setCursor(16, 40);
    display.print("CHECK MPU SOLDER");
  }
  drawSparkle(static_cast<int>(starX), static_cast<int>(starY));
  display.drawCircle(static_cast<int>(starX), static_cast<int>(starY), 1, SSD1306_WHITE);
  const int left = static_cast<int>(basketX) - BASKET_WIDTH / 2;
  display.fillRect(left, BASKET_Y + 3, BASKET_WIDTH, 2, SSD1306_WHITE);
  display.fillRect(left, BASKET_Y - 1, 2, 5, SSD1306_WHITE);
  display.fillRect(left + BASKET_WIDTH - 2, BASKET_Y - 1, 2, 5, SSD1306_WHITE);
}

void drawSettings() {
  display.clearDisplay();
  display.setTextSize(1);
  const char *const values[SETTING_COUNT] = {
    BRIGHTNESS_NAMES[settings.brightness],
    SLEEP_NAMES[settings.autoSleep],
    ON_OFF_NAMES[settings.needs],
    ON_OFF_NAMES[settings.moodLight],
  };
  for (int row = 0; row < SETTING_COUNT; row++) {
    const int y = 2 + row * 13;
    if (row == selectedSetting) {
      display.fillRoundRect(0, y - 2, SCREEN_WIDTH, 12, 3, SSD1306_WHITE);
      display.setTextColor(SSD1306_BLACK);
    } else {
      display.setTextColor(SSD1306_WHITE);
    }
    display.setCursor(6, y);
    display.print(SETTING_NAMES[row]);
    display.setCursor(80, y);
    display.print(values[row]);
  }
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(6, 55);
  display.print("HOLD 2: BACK");
}

void drawCurrentView() {
  if (currentView == MENU_VIEW) {
    drawMenu();
  } else if (currentView == LEVEL_VIEW) {
    drawLevel();
  } else if (currentView == GAME_VIEW) {
    drawGame();
  } else if (currentView == SETTINGS_VIEW) {
    drawSettings();
  } else if (currentView == STATS_VIEW) {
    drawStats();
  } else {
    drawPet();
  }
  display.display();
}

void setup() {
  Serial.begin(115200);
  pinMode(LED_RED_PIN, OUTPUT);
  pinMode(LED_GREEN_PIN, OUTPUT);
  pinMode(LED_BLUE_PIN, OUTPUT);

  setRgbLed(false, false, false); // Start with LED off
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN);
  setUpButton(buttonOne);
  setUpButton(buttonTwo);
  loadPet();

  if (!display.begin(SSD1306_SWITCHCAPVCC, OLED_ADDRESS)) {
    Serial.println("OLED not found. Check power, GND, SDA, SCL, and address.");
    while (true) {
      delay(10);
    }
  }

  display.setRotation(SCREEN_ROTATION);
  applyBrightness();

  findMpu();

  if (USE_DHT11) {
    dht.begin();
    dhtFound = true;
  }

  randomSeed(esp_random());
  lastActivityAt = millis();
  lastNeedsAt = millis();
  drawCurrentView();
}

void loop() {
  updateMpu();
  updateDht();
  updatePetTimers();
  handleButtons();
  updateNeeds();
  updateScreenSleep();
  updateRgbLed();

  if (screenAsleep) {
    delay(30);  // Nothing to draw while the screen is off.
    return;
  }

  if (currentView == MENU_VIEW) {
    updateMenuBall();
  } else if (currentView == GAME_VIEW) {
    updateGame();
  } else {
    checkForShake();
  }

  drawCurrentView();
  delay(16);  // Smooth display updates without making the code complicated.
}
