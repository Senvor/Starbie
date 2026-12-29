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
#include <base64.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <Preferences.h>
#include <math.h>
#include <time.h>
#include <BLE.h>  // Needs version 4 or newer of the "esp32" boards package.
#include <HTTPClient.h>
#include <WiFi.h>
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_crt_bundle.h>
#include <mqtt_client.h>

const char *const STARBIE_VERSION = "2.7.2";  // The website compares this one with the newest.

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
  CHASE_REACTION,
  EAT_REACTION,
  PAT_REACTION,
  // These play by themselves, so don't use them in the menu.
  BLAST_REACTION,
  CLEAN_REACTION,
  UFO_REACTION,
  BUTTERFLY_REACTION,
  GIFT_REACTION,
  DRINK_REACTION,
};

struct MenuItem {
  const char *label;
  int joyChange;
  int energyChange;
  int fullnessChange;
  PetReaction reaction;
};

const MenuItem MENU_ITEMS[] = {
  {"NAP",   1,  18, -4, NAP_REACTION},   // top: yawn, then sleep under a blanket
  {"PLAY", 12, -9, -5, CHASE_REACTION},  // right: chase a ball
  {"FEED",  3,  2,  18, EAT_REACTION},   // bottom: eat a cookie
  {"PET",   7,  0,  0, PAT_REACTION},   // left: get patted on the head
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
const int NAP_SHAKE_SWINGS = 4;           // A nap only ends with a real shake, to and fro.
const uint16_t SHAKE_SWING_MS = 400;      // The longest time between two swings.
const uint16_t JUST_WOKEN_MS = 1500;      // Then moving Starbie does nothing yet.

// Shake is the only movement that has an effect outside the radial menu.
const int SHAKE_JOY_CHANGE = 5;
const int SHAKE_ENERGY_CHANGE = -2;
const int SHAKE_FULLNESS_CHANGE = -1;

// --- Buttons, levels, and the Star Catch game -----------------------------
const uint32_t GO_HOME_MS = 12000;        // Forgotten pages close by themselves.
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

// --- Moves you can teach Starbie ------------------------------------------
// Open the menu, tilt to an action and hold Button 1. Then do any move you like
// a few times. A small neural network on the board learns it, and from then on
// that move does that action. Everything is learned and kept on the board.
const int MOVE_EXAMPLES = 5;        // How many times you show each move.
const float MOVE_SURE_ENOUGH = 0.8f;  // Bigger is pickier, from 0 to 1.

// --- Food, and what goes wrong with it -------------------------------------
// FEED opens a second menu with the first four, at TOP, RIGHT, BOTTOM and LEFT.
struct Food {
  const char *label;
  int joyChange;
  int energyChange;
  int fullnessChange;
  bool junk;   // Too much of this without an apple makes Starbie sick.
};
enum FoodNumber {
  COOKIE,
  CAKE,
  APPLE,
  CHILLI,
  MEDICINE,    // Takes the cake's place in the menu while Starbie is sick.
};
const Food FOODS[] = {
  {"COOKIE", 3, 2, 18, true},
  {"CAKE", 12, 2, 30, true},
  {"APPLE", 2, 6, 10, false},
  {"CHILLI", 8, 15, 8, false},   // Hot, hot, hot!
  {"MEDS", -3, 0, 0, false},
};
const int FOOD_COUNT = sizeof(FOODS) / sizeof(FOODS[0]);

const int MEALS_TO_BLAST = 3;     // This many when it is already 100% full.
const uint32_t STUFFED_MS = 60000;      // How long it takes to forget one of those.
const uint32_t GHOST_MS = 60000;
const int JUNK_TO_GET_SICK = 5;
const int MOST_POOPS = 3;
const int POOP_X[MOST_POOPS] = {8, 108, 58};
const uint32_t POOP_SOONEST_MS = 40000;
const uint32_t POOP_LATEST_MS = 90000;
const uint32_t EVENT_SOONEST_MS = 4UL * 60UL * 1000UL;  // UFO, butterfly or gift.
const uint32_t EVENT_LATEST_MS = 9UL * 60UL * 1000UL;

// --- LED colours --------------------------------------------------------------
// Only one of the three colours is on at a time. Mixing them looked green with big
// resistors, because green shines far brighter than red and blue. It also gets less
// power for that reason. In percent, and you can change it on the website.
const int GREEN_STRENGTH = 25;
const uint16_t LED_TUNE_MS = 4000;   // It shows green while you are changing that.
const uint16_t LED_HAPPY_MS = 3000;  // A happy Starbie shows the next colour this often.
const uint16_t LED_TEST_MS = 1500;   // The test shows red, green and blue, for this long each.

// --- Focus, water and lasting moods ------------------------------------------
const int FOCUS_MINUTES = 25;        // When you start it on Starbie itself.
const int FOCUS_XP = 10;
const int FOCUS_CALM_XP = 5;         // Extra if you never picked Starbie up.
const uint32_t FOCUS_MAD_MS = 3500;
const int WATER_MINUTES = 60;        // Until you choose something else on the website.
const int WATER_STARTS = 8;          // No reminders at night. Hours, from 0 to 23.
const int WATER_ENDS = 22;
const uint32_t WATER_WAIT_MS = 10UL * 60UL * 1000UL;  // Then it stops asking.

// Being nice adds to today's kindness, and bonks take some away. It decides what
// kind of day Starbie has tomorrow.
const int GRUMPY_BELOW = -15;
const int CHEERFUL_FROM = 15;
const int KIND_TO_CHEER_UP = 5;      // This many nice things end a grumpy day.

// --- Badges -----------------------------------------------------------------
struct Badge {
  const char *name;  // Up to 13 letters.
  const char *how;   // Up to 20 letters.
};
enum BadgeNumber {
  FRIEND_BADGE, BLAST_BADGE, STAR_BADGE, TEACHER_BADGE,
  BONK_BADGE, UFO_BADGE, GROWN_BADGE, SPICY_BADGE,
};
const Badge BADGES[] = {  // Same order as above.
  {"BEST FRIEND", "PET IT 100 TIMES"},
  {"KABOOM", "OVERFEED IT"},
  {"STAR HUNTER", "CATCH 25 STARS"},
  {"TEACHER", "TEACH IT A MOVE"},
  {"BONK MASTER", "BONK IT 15 TIMES"},
  {"ABDUCTED", "MEET THE UFO"},
  {"GROWN UP", "REACH LEVEL 10"},
  {"SPICY", "GIVE IT A CHILLI"},
};
const int BADGE_COUNT = sizeof(BADGES) / sizeof(BADGES[0]);

// --- Growing up, nights and special days -----------------------------------
const int KID_LEVEL = 5;        // A baby until this level...
const int GROWN_UP_LEVEL = 10;  // ...and a grown-up with a scarf from this one.
const int NIGHT_STARTS = 22;    // Hours, from 0 to 23.
const int NIGHT_ENDS = 6;
const uint32_t RING_MS = 3UL * 60UL * 1000UL;  // The alarm gives up after this long.

// Year 0 means every year. Holi and Diwali move, so add their next dates here.
struct SpecialDay {
  int year;
  int month;
  int day;
  const char *greeting;  // Up to 20 letters.
};
const SpecialDay SPECIAL_DAYS[] = {
  {0, 1, 1, "happy new year!"},
  {0, 1, 26, "republic day!"},
  {0, 2, 14, "love you <3"},
  {2027, 3, 22, "happy holi!"},
  {0, 8, 15, "jai hind!"},
  {2027, 10, 29, "happy diwali!"},
  {2028, 10, 17, "happy diwali!"},
  {2029, 11, 5, "happy diwali!"},
  {0, 10, 31, "boo!"},
  {0, 12, 25, "merry christmas!"},
};

// --- Phone remote, clock and weather ---------------------------------------
// The remote is a web page: https://starbie.senvor.dev. It uses Bluetooth on a
// phone and the USB cable on a computer. Wi-Fi is only for the clock and the
// weather. You type its password into that page over USB, and it is saved on the
// board, so it must never be written in this file.
const char *const BLE_NAME = "Starbie";
const char *const BLE_SERVICE_ID = "5ba7b1e0-7c1d-4e55-9a3c-57a2b1e00001";
const char *const BLE_COMMAND_ID = "5ba7b1e0-7c1d-4e55-9a3c-57a2b1e00002";
const char *const BLE_STATE_ID = "5ba7b1e0-7c1d-4e55-9a3c-57a2b1e00003";
const char *const BLE_SCREEN_ID = "5ba7b1e0-7c1d-4e55-9a3c-57a2b1e00004";
// Wi-Fi and online play can only be changed here. The first time, the phone has to
// type the 6-digit code from Starbie's screen, and then everything is encrypted.
const char *const BLE_SECURE_ID = "5ba7b1e0-7c1d-4e55-9a3c-57a2b1e00005";
const uint32_t PAIRING_CODE_MS = 60000;
const uint16_t BLE_SCREEN_MS = 100;  // How often a phone gets a new picture.
const uint32_t WEATHER_INTERVAL_MS = 20UL * 60UL * 1000UL;
const uint32_t WEATHER_RETRY_MS = 2UL * 60UL * 1000UL;
const uint32_t SAY_MS = 8000;

// When ONLINE is on, anyone who opens the web page can feed, pet and shake this
// Starbie, and write up to 20 letters on its screen. isFriendly() stops the worst
// words, links and phone numbers, but no filter catches everything. Visitors can't
// change settings, or see your city or Wi-Fi. Messages go through a free public
// server, so never add anything private to publicStateAsJson().
// The server is tried in these ways, in turn. The first one needs the least memory:
// everything here is public, so encrypting it would protect nothing.
const char *const ONLINE_SERVERS[] = {
  "mqtt://broker.hivemq.com:1883",
  "ws://broker.hivemq.com:8000/mqtt",   // For networks that block the first one.
  "mqtts://broker.hivemq.com:8883",
};
const uint32_t ONLINE_GIVE_UP_MS = 30000;
const uint32_t ONLINE_COOLDOWN_MS = 4000;  // Everybody shares this one wait.
const uint32_t ONLINE_STATE_MS = 15000;
const uint32_t ONLINE_PICTURE_MS = 400;     // Only while somebody is watching.
const int TOP_SCORE_COUNT = 5;

// New versions come from here. The connection is checked with certificates, and the
// download has to match its checksum before Starbie starts using it.
const char *const UPDATE_ADDRESS = "https://starbie.senvor.dev/install/";

// --- Your pet's bitmap and animation -------------------------------------
// This is a 32 by 32, one-bit drawing of Starbie.
// You can replace it with your own art later; keep these size values matched
// to the sprite array you paste in.
const int PET_SPRITE_WIDTH = 32;
const int PET_SPRITE_HEIGHT = 32;

// The pet wanders around and stops now and then. NAP, PLAY, FEED and PET each
// have their own little scene; these are the times that make up each one.
const uint16_t PET_WALK_PIXEL_MS = 70;
const uint16_t PET_HOP_MS = 450;
const int PET_HOP_HEIGHT = 12;

// --- Shake physics --------------------------------------------------------
// Tilting or shaking the board throws Starbie and its toy ball around. The pull
// on them comes from the real motion sensor, so they fall towards whichever side
// you hold downwards.
const float PHYSICS_STRENGTH = 55.0f;     // Bigger makes every shake wilder.
const float PHYSICS_FLOOR_PULL = 3.0f;    // Lets it land when the board is flat.
const float PHYSICS_BOUNCE = 0.72f;       // 0 is a sandbag, 1 is a rubber ball.
const float PHYSICS_MAX_SPEED = 420.0f;   // Pixels per second.
const float TIP_OVER_TILT = 3.2f;         // Tilt this far and Starbie slides off its feet.
const float STAND_UP_TILT = 2.0f;         // Closer to level than this, it stands up again.
const uint16_t TUMBLE_MIN_MS = 1200;      // Keeps tumbling at least this long after a shake.
const uint16_t LEVEL_BEFORE_STANDING_MS = 350;
const uint16_t BONK_COMBO_MS = 2500;      // The bonk counter restarts after this pause.
const uint16_t TUMBLE_LAND_MS = 350;      // Getting back on its feet.
const uint16_t DIZZY_MS = 1800;

// Things that make Starbie angry. Patting or feeding it calms it down.
const int ANGRY_BONKS = 6;                // In one go
const int ANGRY_SHAKES = 3;               // Within...
const uint32_t ANGRY_SHAKES_MS = 25000;
const int ANGRY_POKES = 6;                // Petting or playing without a break, within...
const uint32_t ANGRY_POKES_MS = 30000;
const uint16_t UPSIDE_DOWN_MS = 4000;     // Held on its head for this long
const uint32_t RANT_EVERY_MS = 5UL * 60UL * 1000UL;  // When it is starving, bored or in a dirty room
const uint16_t ANGRY_MS = 20000;

const uint32_t NAP_DURATION_MS = 48000;
const uint16_t NAP_YAWN_MS = 1100;

const uint16_t COOKIE_DROP_MS = 700;     // The cookie falls and bounces.
const uint16_t COOKIE_BITE_MS = 600;
const uint8_t COOKIE_BITES = 4;
const uint16_t COOKIE_HAPPY_MS = 1000;

const uint16_t BALL_CHASE_MS = 3200;
const uint16_t BALL_HEADER_MS = 1500;    // Bouncing the ball on its head.
const float BALL_CHASE_SPEED = 0.1f;     // Pixels per millisecond.

const uint16_t PAT_DURATION_MS = 3200;
const uint16_t FIRE_MS = 1600;           // Extra time for the chilli.
const uint16_t LAST_BITE_MS = COOKIE_DROP_MS + COOKIE_BITES * COOKIE_BITE_MS + 500;  // Then it bursts.
const uint16_t BLAST_SWELL_MS = 1700;
const uint16_t BLAST_DURATION_MS = 5000;
const uint16_t CLEAN_DURATION_MS = 1800;
const uint16_t UFO_DURATION_MS = 7500;
const uint16_t BUTTERFLY_DURATION_MS = 8000;
const uint16_t GIFT_DURATION_MS = 5500;
const uint16_t DRINK_DURATION_MS = 3000;
const uint16_t DREAM_MS = 9000;          // One dream, and a short pause after it.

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

// With a hat on, the flower makes room for a second ear.
const uint8_t PROGMEM PLAIN_SPRITE[] = {
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x03, 0xc0, 0x03, 0xc0,
  0x07, 0xe0, 0x07, 0xe0,
  0x0e, 0x70, 0x0e, 0x70,
  0x1c, 0x38, 0x1c, 0x38,
  0x18, 0x18, 0x18, 0x18,
  0x18, 0x1f, 0xf8, 0x18,
  0x18, 0x7f, 0xfe, 0x18,
  0x1d, 0xf0, 0x0f, 0xb8,
  0x0f, 0xc0, 0x03, 0xf0,
  0x07, 0x00, 0x00, 0xe0,
  0x0e, 0x00, 0x00, 0x70,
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
const uint8_t PROGMEM BABY_SPRITE[] = {
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x0c, 0x60, 0x00,
  0x00, 0x0c, 0x60, 0x00,
  0x00, 0x02, 0x80, 0x00,
  0x00, 0x01, 0x00, 0x00,
  0x03, 0xe1, 0x07, 0xc0,
  0x07, 0x70, 0x0e, 0xe0,
  0x06, 0x3f, 0xfc, 0x60,
  0x06, 0x3f, 0xfc, 0x60,
  0x07, 0xf0, 0x0f, 0xe0,
  0x03, 0xc0, 0x03, 0xc0,
  0x01, 0x80, 0x01, 0x80,
  0x03, 0x00, 0x00, 0xc0,
  0x03, 0x00, 0x00, 0xc0,
  0x03, 0x00, 0x00, 0xc0,
  0x06, 0x00, 0x00, 0x60,
  0x06, 0x00, 0x00, 0x60,
  0x03, 0x00, 0x00, 0xc0,
  0x03, 0x00, 0x00, 0xc0,
  0x03, 0x00, 0x00, 0xc0,
  0x01, 0x80, 0x01, 0x80,
  0x01, 0xc0, 0x03, 0x80,
  0x00, 0xf0, 0x0f, 0x00,
  0x00, 0x3f, 0xfc, 0x00,
  0x00, 0x0f, 0xf0, 0x00,
  0x00, 0x00, 0x00, 0x00,
  0x00, 0x00, 0x00, 0x00,
};

// Each number is one row of a hat, and its lowest bit is the leftmost pixel.
struct Hat {
  const char *name;
  int level;   // Needed to wear it.
  int width;
  int height;
  int right;   // Moves it sideways.
  int up;      // Moves it up from the head, and for a baby.
  int babyUp;
};
const int HAT_COUNT = 7;  // Number 0 is no hat, just the flower.
const Hat HATS[HAT_COUNT] = {
  {"NONE", 1, 0, 0, 0, 0, 0},
  {"BOW", 3, 13, 9, 0, -2, -2},
  {"CAP", 5, 18, 8, 2, -1, -1},
  {"PARTY", 7, 11, 12, 0, -2, -2},
  {"CROWN", 10, 13, 8, 0, -2, -2},
  {"HALO", 15, 15, 10, 0, 4, 1},
  {"WIZARD", 20, 16, 12, 0, -2, -2},
};
const uint32_t HAT_ROWS[HAT_COUNT][14] = {
  {0},
  // BOW
  {0x01c07, 0x01e0f, 0x01f1f, 0x01fbf, 0x00ffe, 0x01fbf, 0x01f1f, 0x01e0f, 0x01c07, 0, 0, 0, 0, 0},
  // CAP
  {0x001f0, 0x007fc, 0x00ffe, 0x01fff, 0x01e0f, 0x01fff, 0x3ffff, 0x3fffc, 0, 0, 0, 0, 0, 0},
  // PARTY
  {0x00020, 0x00070, 0x00020, 0x00070, 0x00050, 0x000f8, 0x000d8, 0x001fc, 0x001ec, 0x0037e, 0x003fe, 0x007ff, 0, 0},
  // CROWN
  {0x01041, 0x018e3, 0x01ce7, 0x01fff, 0x01fff, 0x01bbb, 0x01fff, 0x01fff, 0, 0, 0, 0, 0, 0},
  // HALO
  {0x00ff8, 0x03006, 0x04001, 0x03006, 0x00ff8, 0x00000, 0x00000, 0x00000, 0x00000, 0x00000, 0, 0, 0, 0},
  // WIZARD
  {0x00300, 0x00380, 0x003c0, 0x003e0, 0x00360, 0x007f0, 0x007f0, 0x00f78, 0x00ff8, 0x01ffc, 0x0ffff, 0x07ffe, 0, 0},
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
const uint16_t MPU_READ_INTERVAL_MS = 10;
const uint16_t MPU_RETRY_INTERVAL_MS = 2000;
const uint8_t MPU_MAX_FAILED_READS = 5;
const float MPU_COUNTS_PER_G = 4096.0f;  // At the plus or minus 8 g range.
const float MPU_COUNTS_PER_DEGREE = 32.8f;  // At plus or minus 1000 degrees per second.
const uint16_t DHT_READ_INTERVAL_MS = 2200;
const uint16_t SHAKE_COOLDOWN_MS = 650;
const uint16_t SETTLE_MS = 3000;     // With the screen off, it has to lie still this long first...
const uint16_t PICKED_UP_MS = 250;   // ...and then a short knock on the table is not enough.
const float STANDARD_GRAVITY = 9.80665f;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1, 400000UL, 400000UL);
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
  TEACH_VIEW,
  TOP_VIEW,
  BADGES_VIEW,
  FOCUS_VIEW,
};

// Every setting is a small number that picks one of the choices below.
struct Settings {
  uint8_t brightness;
  uint8_t autoSleep;
  uint8_t needs;
  uint8_t moodLight;
  uint8_t phone;
  uint8_t online;
  uint8_t hat;
  uint8_t share;     // Visitors see the real screen.
  int birthday;      // Month * 100 + day, or 0.
  int alarmMinute;   // Minutes after midnight, or -1.
  int waterMinutes;  // Between two reminders, or 0.
  int green;         // Strength of the green light, in percent.
};

// What has to survive when the power goes off, besides the stats.
struct PetLife {
  uint8_t poops;
  uint8_t sick;
  uint8_t unused;
  uint8_t version;         // 0 is from 2.6.0, which had 16 badges, and 1 from 2.6.1.
  uint32_t badges;         // One bit for each badge.
  int16_t kindness;        // Of today.
  uint16_t pets;
  uint16_t today;          // Which day that was, or 0.
  uint8_t temper;          // One of the tempers below, all day long.
  uint8_t glasses;         // Of water, today.
  uint16_t unused2[2];
};

enum Temper {
  ORDINARY_DAY,
  CHEERFUL_DAY,
  GRUMPY_DAY,
};

struct TopScore {
  char name[9];
  uint16_t score;
};

struct OnlineCommand {
  uint8_t number;  // Which one of ONLINE_COMMANDS, or ONLINE_COMMAND_COUNT for own text.
  char text[21];
};

struct NetSettings {
  char network[33];
  char password[65];
  char city[41];
};

// This is a real, very small neural network. Each move becomes 73 numbers: 12
// moments with 6 sensor values each, and how long it took. Those go through 16
// "neurons" to 5 answers: "none of these" and one for each menu action.
const int MOVE_MOMENTS = 12;
const int MOVE_CHANNELS = 6;
const int MOVE_INPUTS = MOVE_MOMENTS * MOVE_CHANNELS + 1;
const int MOVE_NEURONS = 16;
const int MOVE_ANSWERS = MENU_ITEM_COUNT + 1;
const uint32_t MOVE_LONGEST_MS = 2000;
const uint32_t MOVE_SHORTEST_MS = 150;
const uint32_t MOVE_QUIET_MS = 300;      // This long still means the move is over.
const uint32_t MOVE_SAMPLE_MS = 20;
const int MOVE_MAX_SAMPLES = 120;
const int MOVE_BEFORE = 3;               // Samples kept from just before it starts.
const int LEARNING_STEPS = 3000;

// Everything is kept as whole numbers from -127 to 127, where 100 means 1.0.
struct Move {
  int8_t values[MOVE_INPUTS];
};

struct MoveMemory {
  uint8_t learned[MENU_ITEM_COUNT];  // 1 when this action has a move.
  Move examples[MENU_ITEM_COUNT][MOVE_EXAMPLES];
};

struct MoveBrain {
  float in[MOVE_NEURONS][MOVE_INPUTS + 1];  // The last one of each row is the bias.
  float out[MOVE_ANSWERS][MOVE_NEURONS + 1];
};

struct MotionSample {
  uint32_t time;
  int8_t values[MOVE_CHANNELS];
};

const int SETTING_COUNT = 6;
const char *const SETTING_NAMES[SETTING_COUNT] = {"BRIGHT", "SLEEP", "NEEDS", "LIGHT", "BLUETOOTH", "ONLINE"};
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
float turnX = 0.0f;  // How fast the board turns, in degrees per second.
float turnY = 0.0f;
float turnZ = 0.0f;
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
float frameMs = 25.0f;             // How long the last frame took.
float ledColor[3] = {0, 0, 0};     // Red, green and blue, 0 to 255.
uint32_t petHopStartedAt = 0;
uint32_t nappingUntil = 0;
PetReaction scene = NAP_REACTION;  // Which scene is playing...
uint32_t sceneStartedAt = 0;       // ...and since when. 0 means no scene.
int petX = 48;                     // Left edge of the pet.
int petFacing = 1;                 // 1 looks right, -1 looks left.
int walkDirection = 1;
int lastDrawnPetX = 48;
uint32_t lastWalkAt = 0;
uint32_t pauseStartsAt = 6000;
uint32_t pauseEndsAt = 8000;

// Shake physics. The pet is a ball with its centre at (tumbleX, tumbleY).
const float TUMBLE_RADIUS = 14.0f;
bool tumbling = false;
float tumbleX = 0.0f;
float tumbleY = 0.0f;
float tumbleSpeedX = 0.0f;          // Pixels per second.
float tumbleSpeedY = 0.0f;
float tumbleAngle = 0.0f;           // Radians.
float tumbleSpin = 0.0f;            // Radians per second.
int bonkCount = 0;
uint32_t lastBonkAt = 0;
uint32_t landingStartedAt = 0;
uint32_t levelSince = 0;
bool gotFurious = false;
const char *angryWords = "";      // What it shouts then.
int shakeCount = 0;
uint32_t firstShakeAt = 0;
int pokeCount = 0;
uint32_t firstPokeAt = 0;
uint32_t lastRantAt = 0;
uint32_t wokeUpAt = 0;            // The screen, not the pet.
bool canWakeUp = false;           // It has been lying still since the screen went off.
uint32_t stillSince = 0;
int walkGoal = -1;                // Where you touched the screen on the website.
float touchedX = 0.0f;            // The same, for the basket in Star Catch.
uint32_t touchedUntil = 0;

uint32_t dizzyUntil = 0;
uint32_t angryUntil = 0;

struct Spark {
  float x;
  float y;
  float speedX;
  float speedY;
  uint32_t endsAt;
};
// A toy ball that always lies around on the home screen.
const float TOY_RADIUS = 4.0f;
float toyX = 100.0f;
float toyY = 20.0f;
float toySpeedX = 0.0f;
float toySpeedY = 0.0f;
uint32_t toyFreeUntil = 0;  // Squeezed out: it may slip past the pet until then.

const int SPARK_COUNT = 16;
Spark sparks[SPARK_COUNT];
int nextSpark = 0;

// MAX, 5 min, no needs, light, phone, not online, no hat, not shared, no birthday, no alarm, water
Settings settings = {2, 2, 0, 1, 1, 0, 0, 0, 0, -1, WATER_MINUTES, GREEN_STRENGTH};
int selectedSetting = 0;
int xp = 0;
int bestScore = 0;
uint32_t levelUpEndsAt = 0;
uint32_t lastNeedsAt = 0;
bool screenAsleep = false;
uint32_t fellAsleepAt = 0;
bool putToSleepByHand = false;  // Then online visitors may not wake it.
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

enum Ringing {
  NOT_RINGING,
  ALARM_RINGING,
  TIMER_RINGING,
  FOCUS_RINGING,
};
int ringing = NOT_RINGING;
uint32_t ringStartedAt = 0;
bool timerRunning = false;
uint32_t timerEndsAt = 0;
bool wearHat = true;                 // Off while takePicture() draws it.
bool plainHead = false;              // Two ears, because a hat goes on later.
volatile int updatePercent = -1;     // -1 means that no update is being installed.
const char *volatile updateMessage = "";
volatile bool updateWanted = false;

PetLife life = {};
int stuffed = 0;                 // Meals while it was already full.
int stuffedBefore = 0;           // Before this meal, because the belly grows bite by bite.
uint32_t stuffedAt = 0;
bool aboutToBlast = false;      // It bursts as soon as it has eaten the last bite.
int junkEaten = 0;
uint32_t ghostUntil = 0;         // 0 means that it is not a ghost.
uint32_t poopAt = 0;             // 0 means that nothing is coming.
bool sickSoon = false;
int eatenFood = COOKIE;
int blastFromLevel = 1;
int cleaningPoops = 0;
const char *giftText = "";
uint32_t nextEventAt = 0;
uint32_t lastLifeMinuteAt = 0;
int selectedBadge = 0;
bool foodMenu = false;           // The tilt menu shows the food instead...
bool funMenu = false;            // ...or what you get by holding Button 1.
uint32_t focusEndsAt = 0;        // 0 means that nobody is focusing.
uint32_t focusLength = 0;
uint32_t focusMadUntil = 0;
uint32_t ledTestAt = 0;          // 0 means no test.
uint32_t ledTuneUntil = 0;
int focusPickups = 0;
bool thirsty = false;            // Asking you to drink something.
uint32_t thirstySince = 0;
uint32_t lastWaterAt = 0;
int kindThings = 0;              // Since this grumpy day began.
int dream = -1;                  // Which one of DREAMS, or -1.
bool byVisitor = false;          // Somebody online is doing this, not its owner.
bool spoke = false;              // say() was used since this was set to false.
char sayText[21] = "";
uint32_t sayUntil = 0;
int32_t lastAlarmDay = -1;

bool isNapping();
bool isNight();
uint32_t sceneDuration();
void saveLife();
void beKind(int amount);
int swollenSize(uint32_t now);
void startScene(PetReaction reaction);
void earnBadge(int badge);
void say(const char *text);
void printAt(int x, int y, const char *text, int size = 1);
bool isFriendly(const char *text);
void wakeScreen();
void stopTumble();
void startOnline();
void handleButtonOne(ButtonEvent event);
void handleButtonTwo(ButtonEvent event);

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

// 0 is a baby, 1 a kid and 2 a grown-up.
int petStage() {
  return petLevel() < KID_LEVEL ? 0 : petLevel() < GROWN_UP_LEVEL ? 1 : 2;
}

void addXp(int amount) {
  const int oldLevel = petLevel();
  xp += amount;
  if (petLevel() > oldLevel) {
    levelUpEndsAt = millis() + 2200;
  }
  if (petLevel() >= GROWN_UP_LEVEL) {
    earnBadge(GROWN_BADGE);
  }
}

// After losing a level, a hat can be out of reach again.
void takeOffHat() {
  if (petLevel() < HATS[settings.hat].level) {
    settings.hat = 0;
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
  changePet(0, 0, 0);  // Puts a damaged save back between 0 and 100.
  xp = max(0, static_cast<int>(preferences.getInt("xp", 0)));
  bestScore = preferences.getInt("best", 0);
  // constrain() keeps a damaged save from ever pointing outside the lists.
  settings.brightness = constrain(static_cast<int>(preferences.getInt("bright", 2)), 0, 2);
  settings.autoSleep = constrain(static_cast<int>(preferences.getInt("sleep", 2)), 0, 2);
  settings.needs = constrain(static_cast<int>(preferences.getInt("needs", 0)), 0, 1);
  settings.moodLight = constrain(static_cast<int>(preferences.getInt("light", 1)), 0, 1);
  settings.phone = constrain(static_cast<int>(preferences.getInt("phone", 1)), 0, 1);
  settings.online = constrain(static_cast<int>(preferences.getInt("online", 0)), 0, 1);
  settings.hat = constrain(static_cast<int>(preferences.getInt("hat", 0)), 0, HAT_COUNT - 1);
  settings.share = constrain(static_cast<int>(preferences.getInt("share", 0)), 0, 1);
  settings.birthday = constrain(static_cast<int>(preferences.getInt("bday", 0)), 0, 1231);
  settings.alarmMinute = constrain(static_cast<int>(preferences.getInt("alarm", -1)), -1, 1439);
  settings.waterMinutes = constrain(static_cast<int>(preferences.getInt("water", WATER_MINUTES)), 0, 600);
  settings.green = constrain(static_cast<int>(preferences.getInt("green", GREEN_STRENGTH)), 2, 100);
  takeOffHat();
  if (preferences.getBytes("life", &life, sizeof(life)) != sizeof(life)) {
    memset(&life, 0, sizeof(life));
  }
  life.poops = min(static_cast<int>(life.poops), MOST_POOPS);
  if (life.version == 0) {  // Keep the badges that still exist.
    const uint8_t oldPlaces[BADGE_COUNT] = {2, 3, 4, 5, 6, 7, 10, 12};
    uint32_t kept = 0;
    for (int i = 0; i < BADGE_COUNT; i++) {
      kept |= (life.badges >> oldPlaces[i] & 1) << i;
    }
    life.badges = kept;
  }
  if (life.version < 2) {
    life.kindness = 0;
    life.today = life.temper = life.glasses = 0;
    life.version = 2;
  }
}

void saveLife() {
  preferences.putBytes("life", &life, sizeof(life));
}

void saveSettings() {
  preferences.putInt("bright", settings.brightness);
  preferences.putInt("sleep", settings.autoSleep);
  preferences.putInt("needs", settings.needs);
  preferences.putInt("light", settings.moodLight);
  preferences.putInt("phone", settings.phone);
  preferences.putInt("online", settings.online);
  preferences.putInt("hat", settings.hat);
  preferences.putInt("share", settings.share);
  preferences.putInt("bday", settings.birthday);
  preferences.putInt("alarm", settings.alarmMinute);
  preferences.putInt("water", settings.waterMinutes);
  preferences.putInt("green", settings.green);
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

// This RGB LED has its common anode connected to 3.3V, so 0 is fully ON and
// 255 is OFF. That is why every value is turned around here.
void setRgbLed(float red, float green, float blue) {
  analogWrite(LED_RED_PIN, 255 - static_cast<int>(red));
  analogWrite(LED_GREEN_PIN, 255 - static_cast<int>(green * settings.green / 100.0f + 0.5f));
  analogWrite(LED_BLUE_PIN, 255 - static_cast<int>(blue));
}

// One channel of a rainbow. Position goes round and round from 0 to 1.
float rainbow(float position) {
  position -= floorf(position);
  return constrain(fabsf(position * 6.0f - 3.0f) - 1.0f, 0.0f, 1.0f) * 255.0f;
}

// Switches everything off except the strongest of the three colours.
void keepStrongest(float color[3]) {
  int best = 0;
  for (int i = 1; i < 3; i++) {
    if (color[i] > color[best]) {
      best = i;
    }
  }
  for (int i = 0; i < 3; i++) {
    if (i != best) {
      color[i] = 0.0f;
    }
  }
}

void updateRgbLed() {
  if (ledTestAt != 0) {
    const uint32_t color = (millis() - ledTestAt) / LED_TEST_MS;
    if (color < 3) {
      setRgbLed(color == 0 ? 255 : 0, color == 1 ? 255 : 0, color == 2 ? 255 : 0);
      return;
    }
    ledTestAt = 0;
  }
  if (millis() < ledTuneUntil) {
    setRgbLed(0, 255, 0);
    return;
  }
  if (screenAsleep || !settings.moodLight) {
    ledColor[0] = ledColor[1] = ledColor[2] = 0.0f;
    setRgbLed(0, 0, 0);
    return;
  }

  const uint32_t now = millis();
  const float breath = 0.65f + 0.35f * sinf(now / 900.0f);
  float target[3] = {0.0f, 255.0f * breath, 0.0f};
  if (ringing) {
    for (int i = 0; i < 3; i++) {
      ledColor[i] = target[i] = (now / 200) % 2 == 0 ? rainbow(now / 900.0f - i / 3.0f) : 0.0f;
    }
  } else if (sceneStartedAt != 0 && scene == BLAST_REACTION) {
    target[0] = (now / 90) % 2 == 0 ? 255.0f : 30.0f;  // Alarm red, faster and faster
    target[1] = now - sceneStartedAt > BLAST_SWELL_MS ? target[0] * 0.5f : 0.0f;
  } else if (ghostUntil != 0) {
    target[1] = 0.0f;
    target[2] = 90.0f * breath;  // Ghostly blue
  } else if (currentView == FOCUS_VIEW) {
    const bool mad = now < focusMadUntil;
    target[0] = mad ? 255.0f : 0.0f;      // Calm green, so that it doesn't distract you
    target[1] = mad ? 0.0f : 60.0f * breath;
    target[2] = mad ? 0.0f : 50.0f * breath;
  } else if (thirsty || (sceneStartedAt != 0 && scene == DRINK_REACTION)) {
    target[1] = 90.0f * breath;           // Water
    target[2] = 255.0f * breath;
  } else if (tumbling && now - lastBonkAt < 120) {
    // Every bonk flashes the next colour of the rainbow straight away.
    const float hue = bonkCount * 0.17f;
    for (int i = 0; i < 3; i++) {
      ledColor[i] = target[i] = rainbow(hue - i / 3.0f);
    }
  } else if (tumbling || now < levelUpEndsAt || currentView == GAME_VIEW ||
             (sceneStartedAt != 0 && scene == CHASE_REACTION)) {
    for (int i = 0; i < 3; i++) {
      target[i] = rainbow(now / 1500.0f - i / 3.0f);
    }
  } else if (isNapping()) {
    target[0] = 20.0f * breath;   // Dim blue night light
    target[1] = 0.0f;
    target[2] = 70.0f * breath;
  } else if (sceneStartedAt != 0 && scene == EAT_REACTION) {
    target[0] = 255.0f;           // Red: yum
    target[1] = 90.0f;
  } else if (sceneStartedAt != 0 && scene == UFO_REACTION) {
    target[2] = 200.0f * breath;  // Alien green
  } else if (sceneStartedAt != 0) {
    target[0] = 255.0f;           // Red: loved
    target[1] = 40.0f;
    target[2] = 120.0f;
  } else if (now >= dizzyUntil && now < angryUntil) {
    target[0] = (now / 200) % 2 == 0 ? 255.0f : 60.0f;  // Flashing red: angry
    target[1] = 0.0f;
  } else if (life.sick) {
    target[0] = 110.0f * breath;  // Sickly green
    target[1] = 150.0f * breath;
  } else if (pet.fullness <= 25) {
    target[0] = (now / 500) % 2 == 0 ? 255.0f : 0.0f;  // Blinking red: hungry
    target[1] = 0.0f;
  } else if (pet.energy <= 25) {
    target[1] = 0.0f;             // Blue: tired
    target[2] = 255.0f * breath;
  } else if (pet.joy <= 25) {
    target[0] = 255.0f * breath;  // Red: needs play
    target[1] = 0.0f;
  } else if (life.temper == GRUMPY_DAY) {
    target[0] = 120.0f * breath;  // Dim red: grumpy
    target[1] = 0.0f;
  } else {                        // Green, blue, red, one after the other: happy
    const int color = (now / LED_HAPPY_MS) % 3;
    target[0] = color == 2 ? 255.0f * breath : 0.0f;
    target[1] = color == 0 ? 255.0f * breath : 0.0f;
    target[2] = color == 1 ? 255.0f * breath : 0.0f;
  }
  keepStrongest(target);

  const float blend = min(1.0f, frameMs / 150.0f);  // Fade between colours.
  for (int i = 0; i < 3; i++) {
    ledColor[i] += (target[i] - ledColor[i]) * blend;
  }
  const float dim = isNight() && !ringing ? 0.35f : 1.0f;  // Don't light up the bedroom.
  float shown[3] = {ledColor[0] * dim, ledColor[1] * dim, ledColor[2] * dim};
  keepStrongest(shown);
  setRgbLed(shown[0], shown[1], shown[2]);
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
    writeMpuRegister(0x1B, 0x10);  // Measure turns up to 1000 degrees per second.
    writeMpuRegister(0x1C, 0x10);  // Measure up to plus or minus 8 g.
    uint8_t chipId = 0;
    readMpuRegisters(0x75, &chipId, 1);
    Serial.printf("Motion sensor at 0x%02X, chip ID 0x%02X\n", address, chipId);
    mpuFound = true;
    mpuFailedReads = 0;
    return;
  }
  // Act as if the board lies flat, so a sensor that comes loose in the middle of
  // a shake can't leave Starbie flying around forever.
  accelerationX = 0.0f;
  accelerationY = 0.0f;
  accelerationZ = STANDARD_GRAVITY;
  turnX = turnY = turnZ = 0.0f;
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

  uint8_t data[14];  // Movement, chip temperature (not used) and turning.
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
      turnX = static_cast<int16_t>((data[8] << 8) | data[9]) / MPU_COUNTS_PER_DEGREE;
      turnY = static_cast<int16_t>((data[10] << 8) | data[11]) / MPU_COUNTS_PER_DEGREE;
      turnZ = static_cast<int16_t>((data[12] << 8) | data[13]) / MPU_COUNTS_PER_DEGREE;
    }
  }
  if (readWorked) {
    mpuFailedReads = 0;
  } else if (++mpuFailedReads >= MPU_MAX_FAILED_READS) {
    findMpu();  // It reset or came loose. Set it up again.
  }
}

void updateDht() {
  // Asking a sensor that isn't there makes the picture stutter, so after a few
  // tries only look for it once a minute.
  static int misses = 0;
  if (!dhtFound || millis() - lastDhtReadAt < (misses < 5 ? DHT_READ_INTERVAL_MS : 60000UL)) {
    return;
  }
  lastDhtReadAt = millis();

  const float newHumidity = dht.readHumidity();
  const float newTemperatureC = dht.readTemperature();
  misses = isnan(newHumidity) ? min(misses + 1, 5) : 0;
  if (!isnan(newHumidity)) {
    humidity = newHumidity;
  }
  if (!isnan(newTemperatureC)) {
    temperatureC = newTemperatureC;
  }
}

struct Dream {
  const char *words;  // What it says when it wakes up. Up to 20 letters.
};
enum DreamNumber {
  COOKIE_DREAM, STAR_DREAM, LOVE_DREAM, ALIEN_DREAM, OCEAN_DREAM, BLAST_DREAM,
};
const Dream DREAMS[] = {  // Same order as above.
  {"dreamed of cookies!"},
  {"dreamed i could fly"},
  {"dreamed of you <3"},
  {"dreamed of aliens..."},
  {"dreamed i'm a fish"},
  {"had a nightmare..."},
};
const int DREAM_COUNT = sizeof(DREAMS) / sizeof(DREAMS[0]);

const int PET_FARTHEST_X = SCREEN_WIDTH - PET_SPRITE_WIDTH;

bool isNapping() {
  return nappingUntil != 0 && millis() < nappingUntil;
}

bool isGhost() {
  return ghostUntil != 0;
}

uint32_t sceneDuration() {
  switch (scene) {
    case EAT_REACTION:
      return COOKIE_DROP_MS + static_cast<uint32_t>(COOKIE_BITE_MS) * COOKIE_BITES + COOKIE_HAPPY_MS +
             (eatenFood == CHILLI ? FIRE_MS : 0);
    case CHASE_REACTION: return BALL_CHASE_MS + BALL_HEADER_MS;
    case BLAST_REACTION: return BLAST_DURATION_MS;
    case CLEAN_REACTION: return CLEAN_DURATION_MS;
    case UFO_REACTION: return UFO_DURATION_MS;
    case BUTTERFLY_REACTION: return BUTTERFLY_DURATION_MS;
    case GIFT_REACTION: return GIFT_DURATION_MS;
    case DRINK_REACTION: return DRINK_DURATION_MS;
    default: return PAT_DURATION_MS;
  }
}

void updatePetTimers() {
  const uint32_t now = millis();
  if (nappingUntil != 0 && !isNapping()) {
    nappingUntil = 0;  // The pet wakes naturally when its nap time is over.
    petHopStartedAt = now;
    if (dream >= 0) {
      say(DREAMS[dream].words);
    }
  }
  if (sceneStartedAt != 0 && now - sceneStartedAt >= sceneDuration()) {
    if (scene == CHASE_REACTION) {  // The ball from the game becomes the toy again.
      toyX = lastDrawnPetX + 16;
      toyY = 16.0f;
      toySpeedX = petFacing * 70.0f;
      toySpeedY = -40.0f;
      toyFreeUntil = now + 300;
    }
    sceneStartedAt = 0;
    petX = constrain(lastDrawnPetX, 0, PET_FARTHEST_X);  // Carry on walking from there.
    walkDirection = petFacing;
    lastWalkAt = now;
    if (sickSoon) {
      sickSoon = false;
      life.sick = 1;
      saveLife();
      say("i feel sick...");
    }
  }
  if (levelUpEndsAt > now && currentView != PET_VIEW) {
    levelUpEndsAt = max(levelUpEndsAt, now + 2200);  // Nobody would see it on another page.
  }
}

// Walks one pixel at a time, turns around at the edges, and sometimes stops to
// look around. Returns true while the pet is really moving.
bool updateWalk(uint32_t now) {
  if (walkGoal >= 0) {
    if (abs(petX - walkGoal) <= 1) {  // There!
      walkGoal = -1;
      pauseStartsAt = now;
      pauseEndsAt = now + 2500;
    } else {
      walkDirection = walkGoal > petX ? 1 : -1;
    }
  }
  if (now >= pauseEndsAt) {
    pauseStartsAt = now + random(4000, 9000);
    pauseEndsAt = pauseStartsAt + random(1500, 3000);
  }
  if (now >= pauseStartsAt && now >= angryUntil && walkGoal < 0) {
    const bool lookBack = now - pauseStartsAt > 500 && now + 400 < pauseEndsAt;
    petFacing = lookBack ? -walkDirection : walkDirection;
    lastWalkAt = now;
    return false;
  }
  if (now - lastWalkAt > 500) {
    lastWalkAt = now;  // Another screen was open. Do not catch up in one jump.
  }
  const uint32_t pixelMs = now < angryUntil || walkGoal >= 0 ? PET_WALK_PIXEL_MS / 3
                           : isNight() || life.sick || isGhost() ? PET_WALK_PIXEL_MS * 2
                                              : PET_WALK_PIXEL_MS;
  while (now - lastWalkAt >= pixelMs) {
    lastWalkAt += pixelMs;
    if (petX + walkDirection < 0 || petX + walkDirection > PET_FARTHEST_X) {
      walkDirection = -walkDirection;
    }
    petX += walkDirection;
  }
  petFacing = walkDirection;
  return true;
}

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

// While the menu is open, the MPU6050 acts like a tiny air mouse. The position
// at the instant Button 1 opens the menu becomes the center for that menu use.
void updateMenuBall() {
  float xTilt;
  float yTilt;
  readTilt(xTilt, yTilt);
  const float targetX = MENU_CENTER_X + (xTilt / MENU_TILT_LIMIT) * MENU_BALL_X_RANGE;
  const float targetY = MENU_CENTER_Y + (yTilt / MENU_TILT_LIMIT) * MENU_BALL_Y_RANGE;

  const float follow = min(1.0f, frameMs * 0.005f);
  // This small amount of smoothing makes the ball feel less jittery.
  menuBallX += (targetX - menuBallX) * follow;
  menuBallY += (targetY - menuBallY) * follow;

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

// ------------------------------- Good and bad care ----------------------------
void say(const char *text) {
  spoke = true;
  strncpy(sayText, text, sizeof(sayText) - 1);
  const uint32_t now = millis();
  const uint32_t age = now - sceneStartedAt;  // The bubble only shows after the scene.
  const uint32_t wait = sceneStartedAt != 0 && age < sceneDuration() ? sceneDuration() - age : 0;
  sayUntil = now + wait + 5000;
}

void earnBadge(int badge) {
  if (life.badges >> badge & 1) {
    return;
  }
  life.badges |= 1UL << badge;
  selectedBadge = badge;
  saveLife();
  char text[21];
  snprintf(text, sizeof(text), "badge: %s", BADGES[badge].name);
  say(text);
}

// A ghost can't do anything.
bool canAct() {
  if (isGhost()) {
    say("boo! i'm a ghost!");
  }
  return !isGhost();
}

// Remembers how nice today was. One nice thing too many doesn't count double.
void beKind(int amount) {
  life.kindness = constrain(life.kindness + amount, -100, 100);
  if (life.temper == GRUMPY_DAY && amount > 0 && ++kindThings >= KIND_TO_CHEER_UP) {
    life.temper = ORDINARY_DAY;
    saveLife();
    say("ok, we're good now");
  }
}

// A new day: yesterday decides how Starbie feels, and the glasses start again.
void updateDay() {
  struct tm parts;
  if (!localClock(&parts)) {
    return;
  }
  const uint16_t today = (parts.tm_year * 366 + parts.tm_yday) % 65000 + 1;
  if (today == life.today) {
    return;
  }
  if (life.today != 0) {
    life.temper = life.kindness <= GRUMPY_BELOW    ? GRUMPY_DAY
                  : life.kindness >= CHEERFUL_FROM ? CHEERFUL_DAY
                                                   : ORDINARY_DAY;
  }
  life.today = today;
  life.kindness = 0;
  life.glasses = 0;
  kindThings = 0;
  saveLife();
}

// ----------------------------------- Focus -----------------------------------
void startFocus(int minutes) {
  stopTumble();
  thirsty = false;
  nappingUntil = 0;
  sceneStartedAt = 0;
  focusPickups = 0;
  focusMadUntil = 0;
  focusLength = minutes * 60000UL;
  focusEndsAt = max(1UL, static_cast<unsigned long>(millis() + focusLength));
  restingX = accelerationX;
  restingY = accelerationY;
  restingZ = accelerationZ;
  currentView = FOCUS_VIEW;
}

void stopFocus() {
  focusEndsAt = 0;
  if (currentView == FOCUS_VIEW) {
    currentView = PET_VIEW;
  }
}

void updateFocus() {
  if (focusEndsAt == 0) {
    return;
  }
  const uint32_t now = millis();
  if (static_cast<int32_t>(now - focusEndsAt) >= 0) {
    const int reward = FOCUS_XP + (focusPickups == 0 ? FOCUS_CALM_XP : 0);
    stopFocus();
    changePet(10, 0, 0);
    beKind(3);
    addXp(reward);
    savePet();
    startRinging(FOCUS_RINGING);
    return;
  }
  if (ringing || screenAsleep) {  // An alarm interrupts it, and it goes on afterwards.
    focusMadUntil = now + 1;                    // Picking it up for that is fine.
    stillSince = now;
    return;
  }
  currentView = FOCUS_VIEW;
  lastActivityAt = now;
  // Moving Starbie means that you are playing with it instead.
  const float moved = fabsf(accelerationX - restingX) + fabsf(accelerationY - restingY) +
                      fabsf(accelerationZ - restingZ);
  if (!mpuFound || now - (focusEndsAt - focusLength) < SETTLE_MS || now < focusMadUntil) {
    stillSince = now;
    restingX = accelerationX;
    restingY = accelerationY;
    restingZ = accelerationZ;
  } else if (moved <= 5.0f) {
    stillSince = now;
  } else if (now - stillSince >= PICKED_UP_MS) {
    focusPickups++;
    focusMadUntil = now + FOCUS_MAD_MS;
  }
}

// ----------------------------------- Water -----------------------------------
void drinkWater() {
  thirsty = false;
  lastWaterAt = millis();
  life.glasses = min(life.glasses + 1, 99);
  beKind(1);
  changePet(2, 0, 0);
  addXp(1);
  savePet();
  saveLife();
  startScene(DRINK_REACTION);
  char text[21];
  snprintf(text, sizeof(text), "glass %d today!", life.glasses);
  say(text);
}

void updateWater() {
  const uint32_t now = millis();
  if (thirsty) {
    if (now - thirstySince >= WATER_WAIT_MS || settings.waterMinutes == 0) {
      thirsty = false;
      lastWaterAt = now;
    }
    return;
  }
  if (settings.waterMinutes == 0 || now - lastWaterAt < settings.waterMinutes * 60000UL) {
    return;
  }
  struct tm parts;
  if (localClock(&parts) && (parts.tm_hour < WATER_STARTS || parts.tm_hour >= WATER_ENDS)) {
    lastWaterAt = now;
    return;
  }
  // Wait until it doesn't interrupt anything.
  if (currentView != PET_VIEW || sceneStartedAt != 0 || tumbling || isGhost() || isNapping() ||
      ringing || focusEndsAt != 0 || (screenAsleep && putToSleepByHand)) {
    return;
  }
  thirsty = true;
  thirstySince = now;
  sayUntil = 0;
  if (screenAsleep) {
    wakeScreen();
  }
  lastActivityAt = now;
}

void startScene(PetReaction reaction) {
  const uint32_t now = max(1UL, static_cast<unsigned long>(millis()));
  if (sceneStartedAt != 0) {
    petX = constrain(lastDrawnPetX, 0, PET_FARTHEST_X);  // It interrupts the scene before it.
  }
  nappingUntil = 0;
  petHopStartedAt = 0;
  dizzyUntil = 0;
  angryUntil = 0;
  scene = reaction;
  sceneStartedAt = now;
  lastDrawnPetX = petX;
  // Turn towards the side of the screen that has more room.
  petFacing = petX > PET_FARTHEST_X / 2 ? -1 : 1;
  if (levelUpEndsAt > now) {
    levelUpEndsAt += sceneDuration();  // Celebrate after the scene.
  }
}

// It could not stop eating. This costs a whole level.
void blast() {
  blastFromLevel = petLevel();
  xp = max(0, xp - XP_PER_LEVEL);
  levelUpEndsAt = 0;
  pet.fullness = 30;
  changePet(-25, 0, 0);
  beKind(-20);
  takeOffHat();
  savePet();
  saveSettings();
  stuffed = 0;
  aboutToBlast = false;
  junkEaten = 0;
  poopAt = 0;
  sickSoon = false;
  if (life.sick) {
    life.sick = 0;
    saveLife();
  }
  startScene(BLAST_REACTION);
  ghostUntil = sceneStartedAt + BLAST_DURATION_MS + GHOST_MS;
  earnBadge(BLAST_BADGE);
}

void feed(int food) {
  const uint32_t now = millis();
  if (aboutToBlast) {
    return;  // Too late!
  }
  if (food == MEDICINE) {
    if (!life.sick) {
      say("but i'm not sick!");
      return;
    }
    life.sick = 0;
    junkEaten = 0;
    saveLife();
  } else {
    stuffedBefore = stuffed;
    if (pet.fullness >= 100) {
      if (byVisitor) {  // Only its owner can make it burst.
        say("too full, thanks!");
        return;
      }
      stuffedAt = now;
      aboutToBlast = ++stuffed >= MEALS_TO_BLAST;
    }
    if (food == APPLE) {
      junkEaten = 0;
    } else if (FOODS[food].junk && !byVisitor && ++junkEaten >= JUNK_TO_GET_SICK) {
      junkEaten = 0;
      sickSoon = !life.sick;
    }
    if (poopAt == 0) {
      poopAt = now + random(POOP_SOONEST_MS, POOP_LATEST_MS);
    }
  }
  changePet(FOODS[food].joyChange, FOODS[food].energyChange, FOODS[food].fullnessChange);
  addXp(XP_PER_ACTION);
  savePet();
  eatenFood = food;
  startScene(EAT_REACTION);
  if (stuffed == 0) {
    beKind(1);
  }
  if (stuffed > 0) {
    say(stuffed == 1   ? "ugh... so full..."
        : aboutToBlast ? "just one more bite.."
                       : "i'm gonna POP!!");
  }
  if (food == CHILLI) {
    earnBadge(SPICY_BADGE);
  }
}

void cleanUp() {
  if (life.poops == 0) {
    say("already clean!");
    return;
  }
  cleaningPoops = life.poops;
  life.poops = 0;
  saveLife();
  changePet(5, 0, 0);
  addXp(XP_PER_ACTION);
  savePet();
  startScene(CLEAN_REACTION);
  beKind(2);
}

void startEvent() {
  const PetReaction events[] = {UFO_REACTION, BUTTERFLY_REACTION, GIFT_REACTION};
  const PetReaction event = events[random(0, 3)];
  if (event == GIFT_REACTION) {
    const int gift = random(0, 3);
    changePet(gift == 0 ? 15 : 0, gift == 1 ? 15 : 0, 0);
    if (gift == 2) {
      addXp(5);
    }
    giftText = gift == 0 ? "JOY!" : gift == 1 ? "ENERGY!" : "+5 XP!";
  } else {
    changePet(3, 0, 0);
  }
  savePet();
  startScene(event);
  if (event == UFO_REACTION) {
    earnBadge(UFO_BADGE);
  }
}

// Everything that happens to Starbie by itself.
void updateLife() {
  const uint32_t now = millis();
  updateDay();
  updateFocus();
  updateWater();
  if (isGhost() && now >= ghostUntil) {
    ghostUntil = 0;
    petHopStartedAt = now;
    say("i'm alive again!");
  }
  if (aboutToBlast && !tumbling && !ringing && currentView == PET_VIEW && !thirsty &&
      (sceneStartedAt == 0 || (scene == EAT_REACTION && now - sceneStartedAt >= LAST_BITE_MS))) {
    blast();
  }
  if (stuffed > 0 && !aboutToBlast && now - stuffedAt >= STUFFED_MS) {
    stuffed--;
    stuffedAt = now;
  }
  const bool free = sceneStartedAt == 0 && !tumbling && !isGhost() && !ringing && !thirsty && focusEndsAt == 0;
  if (poopAt != 0 && now >= poopAt && free && !isNapping()) {
    poopAt = 0;
    if (life.poops < MOST_POOPS) {
      life.poops++;
      saveLife();
      petHopStartedAt = now;
      say("oops... i pooped");
    }
  }

  if (free && !isNapping() && !screenAsleep && currentView == PET_VIEW && now >= angryUntil &&
      now - lastRantAt >= RANT_EVERY_MS) {
    lastRantAt = now;
    if (pet.fullness <= 10) {
      makeAngry("FEED ME NOW!!");
    } else if (life.poops == MOST_POOPS) {
      makeAngry("CLEAN MY ROOM!!");
    } else if (pet.joy <= 10) {
      makeAngry("PLAY WITH ME!!");
    }
  }

  if (nextEventAt == 0) {
    nextEventAt = now + random(EVENT_SOONEST_MS, EVENT_LATEST_MS);
  } else if (now >= nextEventAt) {
    if (free && !isNapping() && !screenAsleep && currentView == PET_VIEW && !life.sick &&
        now >= angryUntil && now >= sayUntil && now >= levelUpEndsAt) {
      nextEventAt = 0;
      startEvent();
    } else if (screenAsleep) {
      nextEventAt = 0;
    }
  }

  if (now - lastLifeMinuteAt < 60000) {
    return;
  }
  lastLifeMinuteAt = now;
  static int savedKindness = 0;
  if (life.kindness != savedKindness) {
    savedKindness = life.kindness;
    saveLife();
  }
  if (!screenAsleep && !isGhost() && (life.poops > 0 || life.sick)) {
    changePet(-life.poops - life.sick, -life.sick, 0);
    savePet();
  }
}

void stopTumble() {
  if (tumbling) {
    tumbling = false;
    petX = constrain(static_cast<int>(tumbleX) - 16, 0, PET_FARTHEST_X);
    lastWalkAt = millis();
  }
}

void makeAngry(const char *words) {
  const uint32_t now = millis();
  angryUntil = max(now, dizzyUntil) + ANGRY_MS;  // First dizzy, then furious.
  pokeCount = shakeCount = 0;
  beKind(-6);
  say(words);
}

// It is flying around right now, and gets angry once it is back on its feet.
void annoy(const char *words) {
  gotFurious = true;
  angryWords = words;
}

void startTumble(bool shaken) {
  if (isGhost()) {
    return;  // Nothing to throw around.
  }
  if (tumbling) {
    landingStartedAt = 0;  // Shaken again while getting up.
    return;
  }
  if (sceneStartedAt != 0) {
    petX = lastDrawnPetX;
    sceneStartedAt = 0;
  }
  petHopStartedAt = 0;
  tumbling = true;
  tumbleX = petX + 16;
  tumbleY = SCREEN_HEIGHT - 16;
  tumbleSpeedX = shaken ? random(-120, 121) : 0.0f;
  tumbleSpeedY = shaken ? -200.0f : 0.0f;  // A shake kicks it off the floor.
  tumbleAngle = 0.0f;
  tumbleSpin = 0.0f;
  bonkCount = 0;
  gotFurious = false;
  landingStartedAt = 0;
  levelSince = 0;
}

void bonk(float wallX, float wallY, float impact) {
  if (impact < 60.0f) {
    return;  // Just resting or rolling along the wall.
  }
  if (millis() - lastBonkAt > BONK_COMBO_MS) {
    bonkCount = 0;
  }
  bonkCount++;
  if (bonkCount >= ANGRY_BONKS && !gotFurious) {
    annoy("OW! STOP THAT!!");
  }
  if (bonkCount >= 15) {
    earnBadge(BONK_BADGE);
  }
  lastBonkAt = millis();
  for (int i = 0; i < 4; i++) {
    Spark &spark = sparks[nextSpark];
    nextSpark = (nextSpark + 1) % SPARK_COUNT;
    spark.x = wallX;
    spark.y = wallY;
    spark.speedX = random(-90, 91);
    spark.speedY = random(-90, 91);
    spark.endsAt = lastBonkAt + 350;
  }
}

// Bounces off a wall. "into" is the speed towards the wall and "along" the
// speed beside it. Rubbing along the wall is what makes Starbie spin.
void bounce(float &into, float &along, float spinDirection) {
  const float slip = along - spinDirection * tumbleSpin * TUMBLE_RADIUS;
  along -= slip * 0.25f;
  tumbleSpin += spinDirection * slip * 0.5f / TUMBLE_RADIUS;
  into *= -PHYSICS_BOUNCE;
}

// The pull of gravity (and of every jolt) on the screen: +x right, +y down.
float pullX() {
  return accelerationX * MENU_X_DIRECTION;
}

float pullY() {
  return accelerationY * MENU_Y_DIRECTION + PHYSICS_FLOOR_PULL;
}

void stepTumble(float seconds) {
  tumbleSpeedX += pullX() * PHYSICS_STRENGTH * seconds;
  tumbleSpeedY += pullY() * PHYSICS_STRENGTH * seconds;
  tumbleSpeedX = constrain(tumbleSpeedX, -PHYSICS_MAX_SPEED, PHYSICS_MAX_SPEED);
  tumbleSpeedY = constrain(tumbleSpeedY, -PHYSICS_MAX_SPEED, PHYSICS_MAX_SPEED);
  tumbleSpin *= 1.0f - 0.6f * seconds;
  tumbleX += tumbleSpeedX * seconds;
  tumbleY += tumbleSpeedY * seconds;
  tumbleAngle += tumbleSpin * seconds;

  const float right = SCREEN_WIDTH - 1 - TUMBLE_RADIUS;
  const float floorY = SCREEN_HEIGHT - 1 - TUMBLE_RADIUS;
  if (tumbleX < TUMBLE_RADIUS && tumbleSpeedX < 0.0f) {
    bonk(0, tumbleY, -tumbleSpeedX);
    bounce(tumbleSpeedX, tumbleSpeedY, 1.0f);
  } else if (tumbleX > right && tumbleSpeedX > 0.0f) {
    bonk(SCREEN_WIDTH - 1, tumbleY, tumbleSpeedX);
    bounce(tumbleSpeedX, tumbleSpeedY, -1.0f);
  }
  if (tumbleY < TUMBLE_RADIUS && tumbleSpeedY < 0.0f) {
    bonk(tumbleX, 0, -tumbleSpeedY);
    bounce(tumbleSpeedY, tumbleSpeedX, -1.0f);
  } else if (tumbleY > floorY && tumbleSpeedY > 0.0f) {
    bonk(tumbleX, SCREEN_HEIGHT - 1, tumbleSpeedY);
    bounce(tumbleSpeedY, tumbleSpeedX, 1.0f);
  }
  tumbleX = constrain(tumbleX, TUMBLE_RADIUS, right);
  tumbleY = constrain(tumbleY, TUMBLE_RADIUS, floorY);
}

void updateTumble() {
  const uint32_t now = millis();
  const float sideways = fabsf(pullX());
  if (!tumbling) {
    // Tilting the board far enough makes a standing Starbie slide or fall.
    if (mpuFound && !isNapping() && sceneStartedAt == 0 && now - wokeUpAt >= JUST_WOKEN_MS &&
        (sideways > TIP_OVER_TILT || pullY() < -1.0f)) {
      startTumble(false);
    }
    return;
  }

  const bool level = sideways < STAND_UP_TILT && pullY() > 0.0f;
  static uint32_t notOnItsHeadAt = 0;
  if (pullY() > -4.0f) {
    notOnItsHeadAt = now;
  } else if (now - notOnItsHeadAt >= UPSIDE_DOWN_MS) {
    annoy("i was UPSIDE DOWN!!");
  }
  if (landingStartedAt != 0) {
    if (now - landingStartedAt >= TUMBLE_LAND_MS) {
      stopTumble();
      if (now - lastBonkAt < BONK_COMBO_MS && bonkCount >= 4) {
        dizzyUntil = now + DIZZY_MS;
      }
      if (gotFurious) {
        makeAngry(angryWords);
      }
    }
    return;
  }

  // Four small steps per frame, so a fast Starbie never skips through a wall.
  for (int i = 0; i < 4; i++) {
    stepTumble(frameMs / 4000.0f);
  }

  // It only gets up once it has stopped moving and the board is level again.
  const bool calm = fabsf(tumbleSpeedX) + fabsf(tumbleSpeedY) < 45.0f;
  if (!level || !calm || now - lastShakeAt < TUMBLE_MIN_MS) {
    levelSince = now;
  } else if (now - levelSince >= LEVEL_BEFORE_STANDING_MS) {
    landingStartedAt = now;
    tumbleAngle = remainderf(tumbleAngle, 2.0f * PI);  // Turn back the short way.
  }
}

void stepToy(float seconds) {
  toySpeedX += pullX() * PHYSICS_STRENGTH * seconds;
  toySpeedY += pullY() * PHYSICS_STRENGTH * seconds;
  toySpeedX *= 1.0f - 0.5f * seconds;  // It rolls to a stop after a while.
  toySpeedX = constrain(toySpeedX, -PHYSICS_MAX_SPEED, PHYSICS_MAX_SPEED);
  toySpeedY = constrain(toySpeedY, -PHYSICS_MAX_SPEED, PHYSICS_MAX_SPEED);
  toyX += toySpeedX * seconds;
  toyY += toySpeedY * seconds;

  // Bump into Starbie. Both are treated as round.
  const float petCenterX = tumbling ? tumbleX : petX + 16;
  const float petCenterY = tumbling ? tumbleY : SCREEN_HEIGHT - 16;
  float awayX = toyX - petCenterX;
  float awayY = toyY - petCenterY;
  const float distance = max(0.1f, sqrtf(awayX * awayX + awayY * awayY));
  const float overlap = TUMBLE_RADIUS + TOY_RADIUS - distance;
  if (overlap > 0.0f && millis() >= toyFreeUntil && !isGhost()) {
    awayX /= distance;
    awayY /= distance;
    toyX += awayX * overlap;
    toyY += awayY * overlap;
    const float petSpeedX = tumbling ? tumbleSpeedX : 0.0f;
    const float petSpeedY = tumbling ? tumbleSpeedY : 0.0f;
    const float closing = (toySpeedX - petSpeedX) * awayX + (toySpeedY - petSpeedY) * awayY;
    if (closing < 0.0f) {
      const float push = -closing * (1.0f + PHYSICS_BOUNCE);
      toySpeedX += awayX * push * 0.85f;  // The ball is much lighter than Starbie.
      toySpeedY += awayY * push * 0.85f;
      if (tumbling) {
        tumbleSpeedX -= awayX * push * 0.15f;
        tumbleSpeedY -= awayY * push * 0.15f;
      }
    }
    const bool standing = !tumbling && !isNapping();
    if (standing && awayX * walkDirection > 0.5f && fabsf(toySpeedX) < 40.0f) {
      toySpeedX = walkDirection * 95.0f;  // Walking into the ball kicks it away.
      toySpeedY = -110.0f;
    }
    const bool outside = toyX < TOY_RADIUS - 1 || toyX > SCREEN_WIDTH - TOY_RADIUS ||
                         toyY < TOY_RADIUS - 1 || toyY > SCREEN_HEIGHT - TOY_RADIUS;
    if (outside) {  // Squeezed against a wall: let it pop out past Starbie.
      toyFreeUntil = millis() + 500;
      toySpeedX = toyX < SCREEN_WIDTH / 2 ? 130.0f : -130.0f;
      toySpeedY = pullY() > 0.0f ? -230.0f : 230.0f;
    }
  }

  const float right = SCREEN_WIDTH - 1 - TOY_RADIUS;
  const float floorY = SCREEN_HEIGHT - 1 - TOY_RADIUS;
  if ((toyX < TOY_RADIUS && toySpeedX < 0.0f) || (toyX > right && toySpeedX > 0.0f)) {
    toySpeedX *= -PHYSICS_BOUNCE;
  }
  if ((toyY < TOY_RADIUS && toySpeedY < 0.0f) || (toyY > floorY && toySpeedY > 0.0f)) {
    toySpeedY = fabsf(toySpeedY) < 14.0f ? 0.0f : toySpeedY * -PHYSICS_BOUNCE;
  }
  toyX = constrain(toyX, TOY_RADIUS, right);
  toyY = constrain(toyY, TOY_RADIUS, floorY);
}

void updateToy() {
  if (sceneStartedAt != 0) {
    return;  // The scenes have the screen to themselves.
  }
  for (int i = 0; i < 4; i++) {
    stepToy(frameMs / 4000.0f);
  }
}

void shakePet() {
  lastShakeAt = millis();
  lastActivityAt = lastShakeAt;
  const bool wasNapping = isNapping();
  nappingUntil = 0;  // A shake wakes a sleeping pet right away.
  if (thirsty) {
    drinkWater();
    return;
  }
  if (!canAct()) {
    return;
  }
  const bool flying = tumbling;  // One long shake counts once.
  startTumble(true);
  if (lastShakeAt - firstShakeAt > ANGRY_SHAKES_MS) {
    firstShakeAt = lastShakeAt;
    shakeCount = 0;
  }
  if (wasNapping) {
    annoy("i was SLEEPING!!");
  } else if (!flying && ++shakeCount >= ANGRY_SHAKES) {
    annoy("STOP SHAKING ME!!");
  }
  changePet(SHAKE_JOY_CHANGE, SHAKE_ENERGY_CHANGE, SHAKE_FULLNESS_CHANGE);
  savePet();
}

void checkForShake() {
  if (!mpuFound || currentView != PET_VIEW) {
    return;
  }

  const float magnitude = sqrtf(accelerationX * accelerationX +
                                accelerationY * accelerationY +
                                accelerationZ * accelerationZ);
  const uint32_t now = millis();
  // One knock is enough to play, but putting a napping Starbie down must not wake it.
  static int swings = 0;
  static uint32_t lastSwingAt = 0;
  static bool wasStrong = false;
  const bool strong = fabsf(magnitude - STANDARD_GRAVITY) >= SHAKE_THRESHOLD;
  if (now - lastSwingAt > SHAKE_SWING_MS || now - wokeUpAt < JUST_WOKEN_MS) {
    swings = 0;
  }
  if (strong && now - lastSwingAt >= (wasStrong ? 120 : 60)) {
    swings++;
    lastSwingAt = now;
  }
  wasStrong = strong;
  if (swings >= (isNapping() ? NAP_SHAKE_SWINGS : 1) && now - lastShakeAt >= SHAKE_COOLDOWN_MS) {
    swings = 0;
    if (ringing) {
      ringing = NOT_RINGING;  // A shake only switches the alarm off.
      lastShakeAt = now;
      return;
    }
    shakePet();
  }
}

void openMenu(bool food) {
  currentView = MENU_VIEW;
  foodMenu = food;
  funMenu = false;
  selectedMenuItem = -1;
  menuBallX = MENU_CENTER_X;
  menuBallY = MENU_CENTER_Y;
  // Calibrate here so every menu starts from however the builder is holding it.
  menuCenterAccelerationX = accelerationX;
  menuCenterAccelerationY = accelerationY;
}

void doAction(int action) {
  const MenuItem &item = MENU_ITEMS[action];
  currentView = PET_VIEW;
  if (!canAct()) {
    return;
  }
  if (item.reaction == EAT_REACTION) {
    feed(COOKIE);
    return;
  }
  if (item.reaction == CHASE_REACTION && (life.sick || pet.energy <= 5)) {
    say(life.sick ? "too sick to play..." : "too tired to play...");
    return;
  }
  const uint32_t now = millis();
  const bool angry = now < angryUntil;
  if (angry && item.reaction != PAT_REACTION) {
    say(item.reaction == NAP_REACTION ? "NO! i'm too angry" : "hmph! NO.");
    return;
  }
  if (!byVisitor && item.reaction != NAP_REACTION) {
    if (now - firstPokeAt > ANGRY_POKES_MS) {
      firstPokeAt = now;
      pokeCount = 0;
    }
    if (++pokeCount >= ANGRY_POKES) {
      sceneStartedAt = 0;
      makeAngry("STOP POKING ME!!");
      return;
    }
  }
  changePet(item.joyChange, item.energyChange, item.fullnessChange);
  addXp(XP_PER_ACTION);
  savePet();
  if (item.reaction == NAP_REACTION) {
    if (sceneStartedAt != 0) {
      petX = constrain(lastDrawnPetX, 0, PET_FARTHEST_X);
    }
    sceneStartedAt = petHopStartedAt = dizzyUntil = angryUntil = 0;
    nappingUntil = millis() + NAP_DURATION_MS;
    dream = -1;
    beKind(1);
    return;
  }
  startScene(item.reaction);
  beKind(1);
  if (item.reaction == PAT_REACTION) {
    if (angry) {
      say("ok... i forgive you");
    }
    life.pets = min(life.pets + 1, 60000);
    if (life.pets % 5 == 0) {
      saveLife();
    }
    if (life.pets >= 100) {
      earnBadge(FRIEND_BADGE);
    }
  }
}

// ------------------------------ Learned moves ------------------------------
MoveMemory moveMemory;               // Only the main loop uses this one...
MoveMemory *studyMemory = nullptr;   // ...and the learning task this copy, only while it learns.
MoveBrain *brain = nullptr;          // The one in use. Nothing was learned yet without one.
MoveBrain *volatile newBrain = nullptr;  // Finished learning, and not in use yet.
volatile int learningPercent = -1;   // -1 means that it is not learning now.
bool learnAgain = false;
MotionSample motion[MOVE_MAX_SAMPLES];
int motionCount = 0;
bool moving = false;
bool moveTooLong = false;
bool waitForQuiet = false;
uint32_t moveStartedAt = 0;
uint32_t lastMovingAt = 0;
uint32_t lastMotionAt = 0;
int teachAction = 0;
int teachCount = 0;
Move teachExamples[MOVE_EXAMPLES];
const char *teachMessage = "";
uint32_t teachEndsAt = 0;

int8_t toMoveValue(float value) {
  return static_cast<int8_t>(constrain(value * 100.0f, -127.0f, 127.0f));
}

// How different two moves are. 0 is exactly the same.
float moveDistance(const Move &one, const Move &two) {
  int32_t sum = 0;
  for (int i = 0; i < MOVE_INPUTS; i++) {
    const int32_t difference = one.values[i] - two.values[i];
    sum += difference * difference;
  }
  return sqrtf(static_cast<float>(sum) / MOVE_INPUTS) / 100.0f;
}

float nearestExample(const Move &move, const Move *examples, int skip) {
  float nearest = 100.0f;
  for (int i = 0; i < MOVE_EXAMPLES; i++) {
    if (i != skip) {
      nearest = min(nearest, moveDistance(move, examples[i]));
    }
  }
  return nearest;
}

// How much your own examples of one move differ from each other.
float moveSpread(const Move *examples) {
  float spread = 0.0f;
  for (int i = 0; i < MOVE_EXAMPLES; i++) {
    spread = max(spread, nearestExample(examples[i], examples, i));
  }
  return spread;
}

// Turns the recording into 12 evenly spaced moments.
void makeMove(uint32_t from, uint32_t to, Move &move) {
  const float length = max(1.0f, static_cast<float>(to - from));
  int at = 0;
  for (int moment = 0; moment < MOVE_MOMENTS; moment++) {
    const float time = length * moment / (MOVE_MOMENTS - 1);
    while (at + 2 < motionCount && motion[at + 1].time - from < time) {
      at++;
    }
    const MotionSample &before = motion[at];
    const MotionSample &after = motion[min(at + 1, motionCount - 1)];
    const float gap = after.time - before.time;
    const float part = gap <= 0.0f ? 0.0f : constrain((time - static_cast<float>(before.time - from)) / gap, 0.0f, 1.0f);
    for (int channel = 0; channel < MOVE_CHANNELS; channel++) {
      move.values[moment * MOVE_CHANNELS + channel] = static_cast<int8_t>(
          lroundf(before.values[channel] + (after.values[channel] - before.values[channel]) * part));
    }
  }
  move.values[MOVE_INPUTS - 1] = toMoveValue(length / MOVE_LONGEST_MS);
}

// Runs the network once. Afterwards answers[] adds up to 1.
void think(const MoveBrain &brain, const float *input, float *neurons, float *answers) {
  for (int n = 0; n < MOVE_NEURONS; n++) {
    float sum = brain.in[n][MOVE_INPUTS];
    for (int i = 0; i < MOVE_INPUTS; i++) {
      sum += brain.in[n][i] * input[i];
    }
    neurons[n] = sum > 0.0f ? sum : 0.1f * sum;
  }
  float biggest = -1e9f;
  for (int a = 0; a < MOVE_ANSWERS; a++) {
    answers[a] = brain.out[a][MOVE_NEURONS];
    for (int n = 0; n < MOVE_NEURONS; n++) {
      answers[a] += brain.out[a][n] * neurons[n];
    }
    biggest = max(biggest, answers[a]);
  }
  float total = 0.0f;
  for (int a = 0; a < MOVE_ANSWERS; a++) {
    answers[a] = expf(answers[a] - biggest);
    total += answers[a];
  }
  for (int a = 0; a < MOVE_ANSWERS; a++) {
    answers[a] /= total;
  }
}

// Shows the network one example with its right answer, and nudges every weight
// a little towards it. This is ordinary backpropagation.
void learnFrom(MoveBrain &brain, const float *input, int rightAnswer, float rate) {
  float neurons[MOVE_NEURONS];
  float answers[MOVE_ANSWERS];
  think(brain, input, neurons, answers);
  float blame[MOVE_NEURONS] = {0.0f};
  for (int a = 0; a < MOVE_ANSWERS; a++) {
    const float error = answers[a] - (a == rightAnswer ? 1.0f : 0.0f);
    for (int n = 0; n < MOVE_NEURONS; n++) {
      blame[n] += error * brain.out[a][n];
      brain.out[a][n] -= rate * error * neurons[n];
    }
    brain.out[a][MOVE_NEURONS] -= rate * error;
  }
  for (int n = 0; n < MOVE_NEURONS; n++) {
    const float step = rate * blame[n] * (neurons[n] > 0.0f ? 1.0f : 0.1f);
    for (int i = 0; i < MOVE_INPUTS; i++) {
      brain.in[n][i] -= step * input[i];
    }
    brain.in[n][MOVE_INPUTS] -= step;
  }
}

// Its own random numbers, so the same examples always teach the same brain.
uint32_t studySeed = 1;
float studyRandom(float from, float to) {
  studySeed ^= studySeed << 13;
  studySeed ^= studySeed >> 17;
  studySeed ^= studySeed << 5;
  return from + (to - from) * ((studySeed >> 8) / 16777216.0f);
}

const Move &randomExample() {
  int action = static_cast<int>(studyRandom(0.0f, MENU_ITEM_COUNT));
  while (!studyMemory->learned[action]) {
    action = (action + 1) % MENU_ITEM_COUNT;
  }
  return studyMemory->examples[action][static_cast<int>(studyRandom(0.0f, MOVE_EXAMPLES))];
}

// One of your examples, slightly stronger or weaker and earlier or later. Nobody
// does a move twice in exactly the same way.
void varyMove(const Move &move, float *input) {
  const float strength = studyRandom(0.8f, 1.2f);
  const float shift = studyRandom(-0.8f, 0.8f);
  for (int moment = 0; moment < MOVE_MOMENTS; moment++) {
    const float place = constrain(moment + shift, 0.0f, MOVE_MOMENTS - 1.001f);
    const int first = static_cast<int>(place);
    const float part = place - first;
    for (int channel = 0; channel < MOVE_CHANNELS; channel++) {
      const float value = move.values[first * MOVE_CHANNELS + channel] * (1.0f - part) +
                          move.values[(first + 1) * MOVE_CHANNELS + channel] * part;
      const bool turning = channel >= 3;  // Gravity does not get stronger.
      input[moment * MOVE_CHANNELS + channel] =
          value * (turning ? strength : 1.0f) / 100.0f + studyRandom(-0.06f, 0.06f);
    }
  }
  input[MOVE_INPUTS - 1] = move.values[MOVE_INPUTS - 1] / 100.0f * studyRandom(0.85f, 1.15f);
}

// Something that is not one of your moves: two moves glued together, a move with
// some directions turned around, or just random wobbling.
bool inventOtherMove(float *input) {
  const int kind = static_cast<int>(studyRandom(0.0f, 3.0f));
  varyMove(randomExample(), input);
  if (kind == 0) {
    float other[MOVE_INPUTS];
    varyMove(randomExample(), other);
    const int cut = static_cast<int>(studyRandom(3.0f, 9.0f)) * MOVE_CHANNELS;
    for (int i = 0; i < cut; i++) {
      input[i] = other[MOVE_INPUTS - 1 - cut + i];
    }
  } else if (kind == 1) {
    for (int channel = 0; channel < MOVE_CHANNELS; channel++) {
      const float change = studyRandom(-1.2f, 0.7f);
      for (int moment = 0; moment < MOVE_MOMENTS; moment++) {
        input[moment * MOVE_CHANNELS + channel] *= change;
      }
    }
  } else {
    for (int channel = 0; channel < MOVE_CHANNELS; channel++) {
      const float middle = studyRandom(-0.5f, 0.5f);
      const float size = studyRandom(0.0f, 0.9f);
      const float speed = studyRandom(0.2f, 1.6f);
      const float start = studyRandom(0.0f, 6.3f);
      for (int moment = 0; moment < MOVE_MOMENTS; moment++) {
        input[moment * MOVE_CHANNELS + channel] = middle + size * sinf(start + moment * speed);
      }
    }
    input[MOVE_INPUTS - 1] = studyRandom(0.1f, 1.0f);
  }
  // Too close to a real one would only confuse it.
  Move made;
  for (int i = 0; i < MOVE_INPUTS; i++) {
    made.values[i] = toMoveValue(input[i]);
  }
  for (int action = 0; action < MENU_ITEM_COUNT; action++) {
    if (studyMemory->learned[action] &&
        nearestExample(made, studyMemory->examples[action], -1) < 0.2f) {
      return false;
    }
  }
  return true;
}

void studyMoves(MoveBrain &brain) {
  studySeed = 20261226;
  for (auto &row : brain.in) {
    for (float &weight : row) {
      weight = studyRandom(-0.15f, 0.15f);
    }
  }
  for (auto &row : brain.out) {
    for (float &weight : row) {
      weight = studyRandom(-0.3f, 0.3f);
    }
  }
  int actions[MENU_ITEM_COUNT];
  int actionCount = 0;
  for (int action = 0; action < MENU_ITEM_COUNT; action++) {
    if (studyMemory->learned[action]) {
      actions[actionCount++] = action;
    }
  }
  float input[MOVE_INPUTS];
  for (int step = 0; step < LEARNING_STEPS; step++) {
    const float rate = 0.03f * (1.0f - 0.9f * step / LEARNING_STEPS);  // Smaller nudges later on.
    if (step % 2 == 0) {
      const int action = actions[(step / 2) % actionCount];
      varyMove(studyMemory->examples[action][(step / 2 / actionCount) % MOVE_EXAMPLES], input);
      learnFrom(brain, input, action + 1, rate);
    } else if (inventOtherMove(input)) {
      learnFrom(brain, input, 0, rate);
    }
    learningPercent = step * 100 / LEARNING_STEPS;
    delay(1);  // Let Starbie move on in the meantime.
  }
}

void learningTask(void *) {
  MoveBrain *next = static_cast<MoveBrain *>(malloc(sizeof(MoveBrain)));
  if (next) {
    studyMoves(*next);
    newBrain = next;  // updateMoves() starts using it.
  }
  learningPercent = -1;
  vTaskDelete(nullptr);
}

// Learns everything again from the saved examples. Takes a few seconds in the
// background, also each time Starbie is switched on.
void startLearning() {
  if (learningPercent >= 0) {
    learnAgain = true;  // updateMoves() starts it once this round is done.
    return;
  }
  learnAgain = false;
  bool any = false;
  for (uint8_t learned : moveMemory.learned) {
    any = any || learned;
  }
  if (!any) {
    free(brain);
    brain = nullptr;
    return;
  }
  if (!studyMemory) {
    studyMemory = static_cast<MoveMemory *>(malloc(sizeof(MoveMemory)));
  }
  if (!studyMemory) {
    return;
  }
  *studyMemory = moveMemory;
  learningPercent = 0;
  if (xTaskCreate(learningTask, "learn", 4096, nullptr, 1, nullptr) != pdPASS) {
    learningPercent = -1;
  }
}

void loadMoves() {
  if (preferences.getBytes("moves", &moveMemory, sizeof(moveMemory)) != sizeof(moveMemory)) {
    memset(&moveMemory, 0, sizeof(moveMemory));
  }
  startLearning();
}

void forgetMoves() {
  memset(&moveMemory, 0, sizeof(moveMemory));
  preferences.remove("moves");
  startLearning();
}

// Says which action a move belongs to, or -1. The network has to be sure, and
// the move has to look like one that you really showed.
int recognizeMove(const Move &move) {
  if (!brain) {
    return -1;
  }
  float input[MOVE_INPUTS];
  float neurons[MOVE_NEURONS];
  float answers[MOVE_ANSWERS];
  for (int i = 0; i < MOVE_INPUTS; i++) {
    input[i] = move.values[i] / 100.0f;
  }
  think(*brain, input, neurons, answers);
  int best = 0;
  for (int a = 1; a < MOVE_ANSWERS; a++) {
    if (answers[a] > answers[best]) {
      best = a;
    }
  }
  const int action = best - 1;
  if (action < 0 || answers[best] < MOVE_SURE_ENOUGH || !moveMemory.learned[action]) {
    return -1;
  }
  const Move *examples = moveMemory.examples[action];
  const float allowed = constrain(moveSpread(examples) * 1.6f, 0.18f, 0.4f);
  return nearestExample(move, examples, -1) <= allowed ? action : -1;
}

void startTeaching(int action) {
  teachAction = action;
  teachCount = 0;
  teachMessage = mpuFound ? "" : "NO MOTION SENSOR";
  teachEndsAt = mpuFound ? 0 : millis() + 2500;
  waitForQuiet = true;
  moving = false;
  motionCount = 0;
  nappingUntil = 0;
  sceneStartedAt = 0;
  lastActivityAt = millis();
  currentView = TEACH_VIEW;
}

void addExample(const Move &move) {
  lastActivityAt = millis();
  if (teachEndsAt != 0) {
    return;
  }
  teachExamples[teachCount++] = move;
  if (teachCount < MOVE_EXAMPLES) {
    return;
  }
  teachEndsAt = millis() + 3000;
  if (moveSpread(teachExamples) > 0.28f) {
    teachMessage = "TOO DIFFERENT";
    return;
  }
  for (int action = 0; action < MENU_ITEM_COUNT; action++) {
    if (action == teachAction || !moveMemory.learned[action]) {
      continue;
    }
    for (const Move &example : teachExamples) {
      if (nearestExample(example, moveMemory.examples[action], -1) < 0.15f) {
        teachMessage = "TOO MUCH LIKE";  // The screen adds the other action's name.
        teachCount = -1 - action;
        return;
      }
    }
  }
  moveMemory.learned[teachAction] = 1;
  memcpy(moveMemory.examples[teachAction], teachExamples, sizeof(teachExamples));
  preferences.putBytes("moves", &moveMemory, sizeof(moveMemory));
  teachMessage = "GOT IT!";
  earnBadge(TEACHER_BADGE);
  startLearning();
}

void useMove(const Move &move) {
  const int action = recognizeMove(move);
  if (action >= 0) {
    stopTumble();  // Doing the move probably threw Starbie around.
    doAction(action);
  }
}

// Watches the motion sensor for something that starts and stops: one move.
void updateMoves() {
  if (newBrain && learningPercent < 0) {
    free(brain);
    brain = newBrain;
    newBrain = nullptr;
  }
  if (studyMemory && learningPercent < 0) {
    free(studyMemory);  // Not needed until it learns something new.
    studyMemory = nullptr;
  }
  if (learnAgain && learningPercent < 0) {
    startLearning();
  }
  const uint32_t now = millis();
  if (currentView == TEACH_VIEW && teachCount == MOVE_EXAMPLES && learningPercent >= 0) {
    teachEndsAt = now + 2500;  // Stay here until it has learned the new move.
    lastActivityAt = now;
  }
  if (currentView == TEACH_VIEW && teachEndsAt != 0 && now >= teachEndsAt) {
    currentView = PET_VIEW;
  }
  const bool teaching = currentView == TEACH_VIEW && teachEndsAt == 0;
  const bool watching = teaching || (currentView == PET_VIEW && brain && sceneStartedAt == 0 && !ringing);
  if (!mpuFound || !watching) {
    moving = false;
    motionCount = 0;
    waitForQuiet = true;
    return;
  }
  if (now - lastMotionAt < MOVE_SAMPLE_MS) {
    return;
  }
  lastMotionAt = now;

  const float pull = sqrtf(accelerationX * accelerationX + accelerationY * accelerationY +
                           accelerationZ * accelerationZ);
  const float turn = sqrtf(turnX * turnX + turnY * turnY + turnZ * turnZ);
  const bool movingNow = turn > 80.0f || fabsf(pull - STANDARD_GRAVITY) > 2.5f;
  if (movingNow) {
    lastMovingAt = now;
  }
  const bool quiet = now - lastMovingAt >= MOVE_QUIET_MS;
  if (waitForQuiet) {
    waitForQuiet = !quiet;
    return;
  }

  if (!moving && motionCount == MOVE_BEFORE) {  // Keep only the newest few.
    memmove(motion, motion + 1, sizeof(MotionSample) * (MOVE_BEFORE - 1));
    motionCount--;
  }
  if (motionCount < MOVE_MAX_SAMPLES) {
    MotionSample &sample = motion[motionCount++];
    sample.time = now;
    const float values[MOVE_CHANNELS] = {
      accelerationX / (2.0f * STANDARD_GRAVITY), accelerationY / (2.0f * STANDARD_GRAVITY),
      accelerationZ / (2.0f * STANDARD_GRAVITY), turnX / 500.0f, turnY / 500.0f, turnZ / 500.0f,
    };
    for (int channel = 0; channel < MOVE_CHANNELS; channel++) {
      sample.values[channel] = toMoveValue(values[channel]);
    }
  }
  if (!moving) {
    if (movingNow) {
      moving = true;
      moveTooLong = false;
      moveStartedAt = motion[0].time;
    }
    return;
  }
  moveTooLong = moveTooLong || now - moveStartedAt > MOVE_LONGEST_MS + MOVE_QUIET_MS;
  if (!quiet) {
    return;
  }

  moving = false;
  if (!moveTooLong && lastMovingAt - moveStartedAt >= MOVE_SHORTEST_MS) {
    Move move;
    makeMove(moveStartedAt, lastMovingAt, move);
    if (teaching) {
      addExample(move);
    } else {
      useMove(move);
    }
  }
  motionCount = 0;
}

void chooseMenuItem() {
  if (selectedMenuItem != -1) {  // Keep the menu open until the ball reaches a choice.
    if (funMenu) {
      if (selectedMenuItem == 0) {
        startFocus(FOCUS_MINUTES);
      } else if (selectedMenuItem == 1) {
        startGame();
      } else {
        currentView = selectedMenuItem == 2 ? BADGES_VIEW : TOP_VIEW;
      }
    } else if (foodMenu) {
      const int food = selectedMenuItem == CAKE && life.sick ? MEDICINE : selectedMenuItem;
      currentView = PET_VIEW;
      if (canAct()) {
        feed(food);
      }
    } else if (selectedMenuItem == 2 && !isGhost()) {
      openMenu(true);  // However you hold it now becomes the new middle.
    } else if (selectedMenuItem == 3 && life.poops > 0 && !isGhost()) {
      currentView = PET_VIEW;
      cleanUp();
    } else {
      doAction(selectedMenuItem);
    }
  }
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
  sceneStartedAt = 0;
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
  if (gameScore >= 25) {
    earnBadge(STAR_BADGE);
  }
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
  const bool touched = static_cast<int32_t>(touchedUntil - millis()) > 0;
  basketX += ((touched ? touchedX : targetX) - basketX) * min(1.0f, frameMs * (touched ? 0.02f : 0.008f));
  basketX = constrain(basketX, BASKET_WIDTH / 2.0f, SCREEN_WIDTH - BASKET_WIDTH / 2.0f);

  starY += min(GAME_START_SPEED + gameScore * GAME_SPEED_PER_STAR, GAME_MAX_SPEED) *
           frameMs / 43.0f;  // The speeds are per 43 ms, whatever the frame rate is.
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

void sleepScreen(bool byHand) {
  stopTumble();  // Otherwise it would count as flying for as long as it sleeps.
  screenAsleep = true;
  fellAsleepAt = millis();
  putToSleepByHand = byHand;
  canWakeUp = false;
  stillSince = fellAsleepAt;
  currentView = PET_VIEW;
  restingX = accelerationX;
  restingY = accelerationY;
  restingZ = accelerationZ;
  display.ssd1306_command(SSD1306_DISPLAYOFF);
}

void wakeScreen() {
  screenAsleep = false;
  lastActivityAt = wokeUpAt = millis();
  display.ssd1306_command(SSD1306_DISPLAYON);
}

void updateScreenSleep() {
  if (screenAsleep) {
    const uint32_t now = millis();
    const float moved = fabsf(accelerationX - restingX) + fabsf(accelerationY - restingY) +
                        fabsf(accelerationZ - restingZ);
    if (!canWakeUp) {  // You are still putting it down, or carrying it somewhere.
      if (moved > 1.5f) {
        restingX = accelerationX;
        restingY = accelerationY;
        restingZ = accelerationZ;
        stillSince = now;
      }
      canWakeUp = mpuFound && now - stillSince >= SETTLE_MS;
    } else if (moved <= 4.0f) {
      stillSince = now;
    } else if (now - stillSince >= PICKED_UP_MS) {
      wakeScreen();  // Picking Starbie up wakes it, just like pressing a button does.
    }
    return;
  }
  const uint32_t sleepAfter = SLEEP_TIMES_MS[settings.autoSleep];
  if (sleepAfter != 0 && millis() - lastActivityAt >= sleepAfter) {
    sleepScreen(false);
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

// ---------------------------- Clock and weather ----------------------------
// This runs in its own task, so a slow internet connection never makes Starbie
// stutter. Wi-Fi is switched off again as soon as the job is done.
enum NetStatus {
  NET_NOT_SET_UP,
  NET_WORKING,
  NET_OK,
  NET_NO_WIFI,      // Wrong password, or the network is out of reach.
  NET_NO_CITY,
  NET_NO_INTERNET,
};

enum Sky {
  SKY_UNKNOWN,
  SKY_SUN,
  SKY_CLOUD,
  SKY_RAIN,
  SKY_SNOW,
};

NetSettings netSettings = {"", "", ""};
SemaphoreHandle_t netLock = nullptr;  // Guards netSettings between the two tasks.
volatile bool netRefresh = true;
volatile int netStatus = NET_NOT_SET_UP;
volatile int outsideTemperature = 0;
volatile int outsideSky = SKY_UNKNOWN;
volatile uint32_t weatherAt = 0;       // When it was last heard.
volatile int32_t clockOffset = 19800;  // Seconds from UTC. India until the weather says otherwise.

void copyText(char *to, const char *from, size_t size) {
  strncpy(to, from, size - 1);
  to[size - 1] = '\0';
}

void loadNetSettings() {
  copyText(netSettings.network, preferences.getString("ssid", "").c_str(), sizeof(netSettings.network));
  copyText(netSettings.password, preferences.getString("pass", "").c_str(), sizeof(netSettings.password));
  copyText(netSettings.city, preferences.getString("city", "").c_str(), sizeof(netSettings.city));
  clockOffset = preferences.getInt("offset", clockOffset);
}

// Finds "name": in a JSON text and reads the number after it.
bool readJsonNumber(const String &json, const char *name, int from, float &value) {
  const String key = String("\"") + name + "\":";
  const int at = json.indexOf(key, from);
  if (at < 0) {
    return false;
  }
  value = json.substring(at + key.length(), at + key.length() + 16).toFloat();
  return true;
}

String encodeForUrl(const char *text) {
  String result;
  for (; *text; text++) {
    if (isalnum(static_cast<unsigned char>(*text))) {
      result += *text;
    } else {
      char code[4];
      snprintf(code, sizeof(code), "%%%02X", static_cast<unsigned char>(*text));
      result += code;
    }
  }
  return result;
}

bool downloadFrom(const String &url, String &answer) {
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  http.useBuiltinCACertBundle();  // Checks that an https server is the real one.
  if (!http.begin(url)) {
    return false;
  }
  const bool worked = http.GET() == 200;
  if (worked) {
    answer = http.getString();
  }
  http.end();
  return worked;
}

bool download(const String &address, String &answer) {
  // A secure connection needs two big blocks of memory. Without those, don't even try.
  const bool enoughMemory = ESP.getFreeHeap() > 60000 && ESP.getMaxAllocHeap() > 20000;
  return (enoughMemory && downloadFrom("https://" + address, answer)) ||
         downloadFrom("http://" + address, answer);
}

int skyFromCode(int code) {
  if (code <= 1) {
    return SKY_SUN;
  }
  if (code <= 48) {
    return SKY_CLOUD;
  }
  return (code >= 71 && code <= 77) || code == 85 || code == 86 ? SKY_SNOW : SKY_RAIN;
}

// The weather comes from open-meteo.com, which is free and needs no key.
int updateFromInternet(const NetSettings &wanted) {
  if (WiFi.status() != WL_CONNECTED) {
    WiFi.mode(WIFI_STA);
    WiFi.begin(wanted.network, wanted.password);
    for (int i = 0; i < 80 && WiFi.status() != WL_CONNECTED; i++) {
      delay(250);
    }
    if (WiFi.status() != WL_CONNECTED) {
      return NET_NO_WIFI;
    }
  }

  if (settings.online) {
    startOnline();  // Visitors don't have to wait for the weather.
  }
  configTime(0, 0, "pool.ntp.org", "time.google.com");
  for (int i = 0; i < 40 && time(nullptr) < 1700000000; i++) {
    delay(250);
  }
  if (wanted.city[0] == '\0') {
    return time(nullptr) > 1700000000 ? NET_OK : NET_NO_INTERNET;
  }

  String answer;
  float latitude;
  float longitude;
  if (!download(String("geocoding-api.open-meteo.com/v1/search?count=1&name=") +
                encodeForUrl(wanted.city), answer)) {
    return NET_NO_INTERNET;
  }
  if (!readJsonNumber(answer, "latitude", 0, latitude) ||
      !readJsonNumber(answer, "longitude", 0, longitude)) {
    return NET_NO_CITY;
  }
  if (!download(String("api.open-meteo.com/v1/forecast?timezone=auto") +
                "&current=temperature_2m,weather_code&latitude=" + String(latitude, 3) +
                "&longitude=" + String(longitude, 3), answer)) {
    return NET_NO_INTERNET;
  }
  float offset;
  float temperature;
  float code;
  const int current = answer.indexOf("\"current\":");
  if (current < 0 || !readJsonNumber(answer, "utc_offset_seconds", 0, offset) ||
      !readJsonNumber(answer, "temperature_2m", current, temperature) ||
      !readJsonNumber(answer, "weather_code", current, code)) {
    return NET_NO_INTERNET;
  }
  if (clockOffset != static_cast<int32_t>(offset)) {
    clockOffset = static_cast<int32_t>(offset);
    preferences.putInt("offset", clockOffset);  // The clock is right even when the weather fails.
  }
  weatherAt = millis();
  outsideTemperature = static_cast<int>(lroundf(temperature));
  outsideSky = skyFromCode(static_cast<int>(code));
  return NET_OK;
}

// ----------------------------- Online visitors -----------------------------
const char *const ONLINE_COMMANDS[] = {"nap", "play", "feed", "pet", "shake", "clean", "hi", "gm", "gn", "cute"};
const char *const ONLINE_THANKS[] = {
  "nap time, thanks!", "that was fun!", "someone fed me!", "a visitor pet me!", "who shook me?!", "so clean, thanks!", "hi from the web!",
  "good morning!", "good night!", "you're so cute!",
};
const char *const RUDE_WORDS[] = {"fuck", "shit", "bitch", "cunt", "nigg", "faggot", "slut", "whore", "porn", "hitler", "nazi", "killyourself"};
const char *const LINK_SIGNS[] = {"http", "www", "://", ".com", ".net", ".org", ".gg", ".io", ".xyz"};
const int ONLINE_COMMAND_COUNT = sizeof(ONLINE_COMMANDS) / sizeof(ONLINE_COMMANDS[0]);
QueueHandle_t onlineCommands = nullptr;
esp_mqtt_client_handle_t onlineClient = nullptr;
volatile bool onlineConnected = false;
volatile int onlineError = 0;             // Why it could not connect. 0 is no error.
volatile uint32_t onlineTryingSince = 0;
int onlineServer = 0;                     // Which one of ONLINE_SERVERS.
char petId[9] = "";
char commandTopic[32] = "";
char stateTopic[32] = "";
char hereTopic[32] = "";
char topTopic[32] = "";
char screenTopic[32] = "";
volatile uint32_t visitorSeenAt = 0;       // 0 means nobody yet.
extern volatile bool publishTop;

// One packed picture of the screen, made for whoever wants it at that moment.
const int PICTURE_ROW_BYTES = SCREEN_WIDTH / 8;
const int PICTURE_BYTES = PICTURE_ROW_BYTES * SCREEN_HEIGHT;
const size_t BLE_PICTURE_SIZE = 512;  // Bluetooth does not allow more.
const size_t USB_PICTURE_SIZE = PICTURE_BYTES + PICTURE_BYTES / 128 + 3;
uint8_t pictureBuffer[USB_PICTURE_SIZE];

// Every board gets its own short name, made from its serial number.
void makePetId() {
  uint64_t serial = ESP.getEfuseMac();
  uint32_t hash = 2166136261UL;
  for (int i = 0; i < 6; i++) {
    hash = (hash ^ static_cast<uint8_t>(serial >> (i * 8))) * 16777619UL;
  }
  snprintf(petId, sizeof(petId), "%08lx", static_cast<unsigned long>(hash));
  snprintf(commandTopic, sizeof(commandTopic), "starbie/v1/%s/do", petId);
  snprintf(stateTopic, sizeof(stateTopic), "starbie/v1/%s/state", petId);
  snprintf(hereTopic, sizeof(hereTopic), "starbie/v1/%s/here", petId);
  snprintf(topTopic, sizeof(topTopic), "starbie/v1/%s/top", petId);
  snprintf(screenTopic, sizeof(screenTopic), "starbie/v1/%s/screen", petId);
}

// This runs in the messaging task, so a command only goes into a queue.
void onOnlineEvent(void *, esp_event_base_t, int32_t id, void *data) {
  const esp_mqtt_event_handle_t event = static_cast<esp_mqtt_event_handle_t>(data);
  if (id == MQTT_EVENT_CONNECTED) {
    esp_mqtt_client_subscribe(event->client, commandTopic, 0);
    esp_mqtt_client_subscribe(event->client, hereTopic, 0);  // Says that somebody is watching.
    publishTop = true;
    onlineConnected = true;
    onlineError = 0;
  } else if (id == MQTT_EVENT_DISCONNECTED) {
    if (onlineConnected) {
      onlineTryingSince = millis();
    }
    onlineConnected = false;
  } else if (id == MQTT_EVENT_ERROR && event->error_handle) {
    const int secureError = event->error_handle->esp_tls_last_esp_err;
    const int refused = event->error_handle->connect_return_code;
    onlineError = secureError ? secureError : refused ? refused : event->error_handle->esp_transport_sock_errno;
    if (onlineError == 0) {
      onlineError = -1;
    }
  } else if (id == MQTT_EVENT_DATA && !event->retain && event->topic_len == static_cast<int>(strlen(hereTopic)) &&
             memcmp(event->topic, hereTopic, event->topic_len) == 0) {
    visitorSeenAt = max(1UL, static_cast<unsigned long>(millis()));
  } else if (id == MQTT_EVENT_DATA && !event->retain) {
    for (uint8_t i = 0; i < ONLINE_COMMAND_COUNT; i++) {
      const int length = strlen(ONLINE_COMMANDS[i]);
      if (event->total_data_len == length && event->data_len == length &&
          memcmp(event->data, ONLINE_COMMANDS[i], length) == 0) {
        const OnlineCommand command = {i, ""};
        xQueueSend(onlineCommands, &command, 0);
      }
    }
    const int textLength = event->data_len - 4;  // Own text looks like "say hello".
    const bool isScore = event->data_len > 4 && memcmp(event->data, "top ", 4) == 0;  // "top 47 SENVOR"
    if (event->total_data_len == event->data_len && textLength > 0 && textLength <= 20 &&
        (isScore || memcmp(event->data, "say ", 4) == 0)) {
      OnlineCommand command = {static_cast<uint8_t>(ONLINE_COMMAND_COUNT + isScore), ""};
      memcpy(command.text, event->data + 4, textLength);
      xQueueSend(onlineCommands, &command, 0);
    }
  }
}

void startOnline() {
  if (onlineClient) {
    return;
  }
  static char clientName[20];
  snprintf(clientName, sizeof(clientName), "starbie-%s", petId);
  esp_mqtt_client_config_t config = {};
  config.broker.address.uri = ONLINE_SERVERS[onlineServer];
  config.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
  config.credentials.client_id = clientName;
  config.session.keepalive = 30;
  config.session.last_will.topic = stateTopic;  // Sent for us if Starbie disappears.
  config.session.last_will.msg = "{\"on\":0}";
  config.session.last_will.retain = 1;
  config.network.reconnect_timeout_ms = 10000;
  onlineTryingSince = millis();
  onlineClient = esp_mqtt_client_init(&config);
  if (onlineClient) {
    esp_mqtt_client_register_event(onlineClient, MQTT_EVENT_ANY, onOnlineEvent, nullptr);
    esp_mqtt_client_start(onlineClient);
  }
}

void stopOnline() {
  if (!onlineClient) {
    return;
  }
  esp_mqtt_client_handle_t client = onlineClient;
  onlineClient = nullptr;  // The main loop stops using it first.
  delay(100);
  if (onlineConnected) {
    esp_mqtt_client_publish(client, stateTopic, "{\"on\":0}", 0, 0, 1);
  }
  onlineConnected = false;
  esp_mqtt_client_stop(client);
  esp_mqtt_client_destroy(client);
}

// Finds "name":"..." in a JSON text and gives the text after it.
String readJsonText(const String &json, const char *name) {
  const String key = String("\"") + name + "\":";
  const int at = json.indexOf(key);
  const int from = at < 0 ? -1 : json.indexOf("\"", at + key.length());
  const int to = from < 0 ? -1 : json.indexOf("\"", from + 1);
  return to < 0 ? String("") : json.substring(from + 1, to);
}

// Downloads the newest version into the other half of the memory. Returns what to
// show on the screen.
const char *installUpdate() {
  String info;
  if (!downloadFrom(String(UPDATE_ADDRESS) + "files.json?t=" + String(millis()), info)) {
    return "NO CONNECTION";
  }
  const String version = readJsonText(info, "version");
  const String checksum = readJsonText(info, "wifiSha256");
  float size = 0.0f;
  if (checksum.length() != 64 || !readJsonNumber(info, "wifiSize", 0, size) || size < 100000.0f) {
    return "NO UPDATE FOUND";
  }
  if (version == STARBIE_VERSION) {
    return "ALREADY THE NEWEST";
  }
  const int total = static_cast<int>(size);
  HTTPClient http;
  http.setConnectTimeout(10000);
  http.setTimeout(10000);
  http.useBuiltinCACertBundle();
  if (!http.begin(String(UPDATE_ADDRESS) + "app.bin?v=" + version) || http.GET() != 200 ||
      http.getSize() != total) {
    http.end();
    return "DOWNLOAD FAILED";
  }
  if (!Update.begin(total) || !Update.setSHA256(checksum.c_str())) {
    http.end();
    return "NO ROOM FOR IT";
  }
  NetworkClient *const from = http.getStreamPtr();
  uint8_t *const part = pictureBuffer;  // Nobody needs it while Starbie is updating.
  int done = 0;
  uint32_t heardAt = millis();
  while (done < total && millis() - heardAt < 20000) {
    const int ready = min(from->available(), 1024);
    const int got = ready > 0 ? from->read(part, min(ready, total - done)) : 0;
    if (got <= 0) {
      delay(5);
      continue;
    }
    if (static_cast<int>(Update.write(part, got)) != got) {
      break;
    }
    done += got;
    heardAt = millis();
    updatePercent = static_cast<int>(done * 100LL / total);
  }
  http.end();
  // end() checks the checksum. Only then the new version is chosen for the next start.
  if (done != total || !Update.end()) {
    Update.abort();
    return "DOWNLOAD FAILED";
  }
  return "DONE! RESTARTING";
}

void runUpdate() {
  if (WiFi.status() != WL_CONNECTED) {
    updateMessage = "NEEDS WI-FI FIRST";
    updatePercent = 0;
    delay(4000);
    updatePercent = -1;
    updateMessage = "";
    return;
  }
  updateMessage = "";
  updatePercent = 0;
  delay(300);      // The main loop stops everything else...
  stopOnline();    // ...so that there is enough memory for a secure connection.
  if (settings.phone) {
    BLE.end(true);
  }
  updateMessage = installUpdate();
  delay(4000);
  ESP.restart();  // Also after a failure, because Bluetooth has to start again.
}

void netTask(void *) {
  uint32_t lastTryAt = 0;
  for (;;) {
    if (updateWanted) {
      updateWanted = false;
      runUpdate();
    }
    const uint32_t wait = netStatus == NET_OK ? WEATHER_INTERVAL_MS : WEATHER_RETRY_MS;
    if (netRefresh || millis() - lastTryAt >= wait) {
      if (netRefresh) {  // Something was changed, so start again from nothing.
        netRefresh = false;
        stopOnline();
        WiFi.disconnect(true);
        netStatus = NET_WORKING;
      }
      NetSettings wanted;
      xSemaphoreTake(netLock, portMAX_DELAY);
      wanted = netSettings;
      xSemaphoreGive(netLock);
      if (wanted.network[0] == '\0') {
        netStatus = NET_NOT_SET_UP;
      } else {
        netStatus = updateFromInternet(wanted);
      }
      if (settings.online && WiFi.status() == WL_CONNECTED) {
        startOnline();  // Stays connected, and reconnects by itself.
      } else if (!settings.online || wanted.network[0] == '\0') {
        stopOnline();
        WiFi.disconnect(true);
        WiFi.mode(WIFI_OFF);
      }
      lastTryAt = millis();
    }
    if (onlineClient && !onlineConnected && WiFi.status() == WL_CONNECTED &&
        millis() - onlineTryingSince >= ONLINE_GIVE_UP_MS) {
      stopOnline();  // Try the next way to reach the server.
      onlineServer = (onlineServer + 1) % (sizeof(ONLINE_SERVERS) / sizeof(ONLINE_SERVERS[0]));
      startOnline();
    }
    if (outsideSky != SKY_UNKNOWN && millis() - weatherAt > 6 * WEATHER_INTERVAL_MS) {
      outsideSky = SKY_UNKNOWN;  // Two hours old. Better none than a wrong one.
    }
    delay(500);
  }
}

bool clockIsSet() {
  return time(nullptr) > 1700000000;
}

// The date and time where Starbie lives.
bool localClock(struct tm *parts) {
  if (!clockIsSet()) {
    return false;
  }
  const time_t localTime = time(nullptr) + clockOffset;
  gmtime_r(&localTime, parts);
  return true;
}

bool isNight() {
  struct tm parts;
  return localClock(&parts) && (parts.tm_hour >= NIGHT_STARTS || parts.tm_hour < NIGHT_ENDS);
}

// What Starbie says today, or nullptr on an ordinary day.
const char *todaysGreeting() {
  struct tm parts;
  if (!localClock(&parts)) {
    return nullptr;
  }
  const int month = parts.tm_mon + 1;
  if (settings.birthday != 0 && settings.birthday == month * 100 + parts.tm_mday) {
    return "happy birthday!";
  }
  for (const SpecialDay &day : SPECIAL_DAYS) {
    if (day.month == month && day.day == parts.tm_mday &&
        (day.year == 0 || day.year == parts.tm_year + 1900)) {
      return day.greeting;
    }
  }
  return nullptr;
}

// ----------------------------- Alarm and timer -----------------------------
void startRinging(int reason) {
  ringing = reason;
  ringStartedAt = millis();
  stopTumble();
  nappingUntil = 0;
  sceneStartedAt = 0;
  currentView = PET_VIEW;
  if (screenAsleep) {
    wakeScreen();
  }
}

void updateAlarms() {
  if (timerRunning && static_cast<int32_t>(millis() - timerEndsAt) >= 0) {
    timerRunning = false;
    startRinging(TIMER_RINGING);
  }
  struct tm parts;
  if (settings.alarmMinute >= 0 && localClock(&parts) &&
      parts.tm_hour * 60 + parts.tm_min == settings.alarmMinute) {
    const int32_t today = parts.tm_year * 366 + parts.tm_yday;
    if (today != lastAlarmDay) {  // Only once a day.
      lastAlarmDay = today;
      startRinging(ALARM_RINGING);
    }
  }
  if (ringing) {
    lastActivityAt = millis();
    if (millis() - ringStartedAt >= RING_MS) {
      ringing = NOT_RINGING;
    }
  }
}

// ---------------------------- Visitors' scores -----------------------------
TopScore topScores[TOP_SCORE_COUNT];
volatile bool publishTop = false;

void loadTopScores() {
  if (preferences.getBytes("tops", topScores, sizeof(topScores)) != sizeof(topScores)) {
    memset(topScores, 0, sizeof(topScores));
  }
}

void saveTopScores() {
  preferences.putBytes("tops", topScores, sizeof(topScores));
  publishTop = true;
}

// A score arrives as "47 SENVOR". Returns true if it is the new number one.
bool addTopScore(const char *text) {
  const int score = atoi(text);
  const char *from = strchr(text, ' ');
  if (score < 1 || score > 999 || !from) {
    return false;
  }
  TopScore entry = {"", static_cast<uint16_t>(score)};
  size_t length = 0;
  for (; *from && length < sizeof(entry.name) - 1; from++) {
    if (isalnum(static_cast<unsigned char>(*from))) {
      entry.name[length++] = toupper(static_cast<unsigned char>(*from));
    }
  }
  entry.name[length] = '\0';
  if (length == 0 || !isFriendly(entry.name)) {
    return false;
  }
  int place = 0;
  while (place < TOP_SCORE_COUNT && topScores[place].score >= score) {
    if (strcmp(topScores[place].name, entry.name) == 0) {
      return false;  // This player already did at least as well.
    }
    place++;
  }
  if (place == TOP_SCORE_COUNT) {
    return false;
  }
  int last = TOP_SCORE_COUNT - 1;  // Everybody down to here moves one place down.
  for (int i = place; i < TOP_SCORE_COUNT; i++) {
    if (strcmp(topScores[i].name, entry.name) == 0) {
      last = i;
      break;
    }
  }
  for (int i = last; i > place; i--) {
    topScores[i] = topScores[i - 1];
  }
  topScores[place] = entry;
  saveTopScores();
  return place == 0;
}

String topScoresAsJson() {
  String json = "[";
  for (const TopScore &top : topScores) {
    if (top.score > 0) {
      json += String(json.length() > 1 ? "," : "") + "{\"n\":\"" + top.name + "\",\"s\":" + String(top.score) + "}";
    }
  }
  return json + "]";
}

// ------------------------------ Phone remote -------------------------------
const int COMMAND_SIZE = 160;
QueueHandle_t phoneCommands = nullptr;
BLECharacteristic stateCharacteristic;
BLECharacteristic screenCharacteristic;
volatile int phonesConnected = 0;  // An old connection can end after a new one began.
volatile bool restartAdvertising = false;
volatile uint32_t pairingCode = 0;
volatile uint32_t pairingStartedAt = 0;
volatile bool pairing = false;
const char TRUSTED_MARK = '\x01';  // In front of commands that came in encrypted.

// ------------------------------ Live picture -------------------------------
// The web page can show what is really on the screen. A picture is one byte that
// says what it is, then the packed pixels, then a checksum.
enum PictureKind {
  WHOLE_PICTURE,
  TOP_HALF,      // Only for pictures that are too full for one Bluetooth message.
  BOTTOM_HALF,
  SCREEN_IS_OFF,
};

// Repeats become two bytes: 126 + how many, and the value. Everything else is
// one byte with how many follow minus 1, and then those. Returns 0 if it doesn't fit.
size_t packBytes(const uint8_t *from, size_t count, uint8_t *to, size_t space) {
  size_t used = 0;
  size_t at = 0;
  while (at < count) {
    size_t run = 1;
    while (at + run < count && run < 129 && from[at + run] == from[at]) {
      run++;
    }
    if (run >= 3) {  // A pair costs less as part of the rest.
      if (used + 2 > space) {
        return 0;
      }
      to[used++] = 126 + run;
      to[used++] = from[at];
      at += run;
      continue;
    }
    size_t different = 1;
    while (at + different < count && different < 128 &&
           (at + different + 2 >= count || from[at + different] != from[at + different + 1] ||
            from[at + different] != from[at + different + 2])) {
      different++;
    }
    if (used + 1 + different > space) {
      return 0;
    }
    to[used++] = different - 1;
    memcpy(to + used, from + at, different);
    used += different;
    at += different;
  }
  return used;
}

size_t packPicture(uint8_t *to, size_t space) {
  static uint8_t pixels[PICTURE_BYTES];
  static bool bottomNext = false;
  size_t used = 0;
  if (screenAsleep || pairing) {  // The pairing code is only for whoever sees the board.
    to[0] = SCREEN_IS_OFF;
  } else {
    memset(pixels, 0, sizeof(pixels));
    // Reading the display's own memory is many times faster than asking for each
    // pixel. There, every byte is a column of 8 pixels.
    const uint8_t *const memory = display.getBuffer();
    const bool turned = display.getRotation() == 2;
    for (int y = 0; y < SCREEN_HEIGHT; y++) {
      const int row = turned ? SCREEN_HEIGHT - 1 - y : y;
      const uint8_t *const line = memory + row / 8 * SCREEN_WIDTH;
      const uint8_t bit = 1 << (row % 8);
      for (int x = 0; x < SCREEN_WIDTH; x++) {
        if (line[turned ? SCREEN_WIDTH - 1 - x : x] & bit) {
          pixels[y * PICTURE_ROW_BYTES + x / 8] |= 0x80 >> (x % 8);
        }
      }
    }
    to[0] = WHOLE_PICTURE;
    used = packBytes(pixels, PICTURE_BYTES, to + 1, space - 2);
    if (used == 0) {  // Too full. Send the two halves in turn.
      to[0] = bottomNext ? BOTTOM_HALF : TOP_HALF;
      used = packBytes(pixels + (bottomNext ? PICTURE_BYTES / 2 : 0), PICTURE_BYTES / 2,
                       to + 1, space - 2);
      bottomNext = !bottomNext;
      if (used == 0) {
        return 0;
      }
    }
  }
  uint8_t checksum = 0;
  for (size_t i = 0; i <= used; i++) {
    checksum = checksum * 31 + to[i];
  }
  to[used + 1] = checksum;
  return used + 2;
}

// Pictures go down the cable as "#" and then base64. If the computer is not
// keeping up, one is left out, so drawing never has to wait.
void sendPictureOverUsb() {
  const size_t size = packPicture(pictureBuffer, sizeof(pictureBuffer));
  const String text = base64::encode(pictureBuffer, size);
  if (size > 0 && Serial.availableForWrite() >= static_cast<int>(text.length()) + 3) {
    Serial.print("#");
    Serial.println(text.c_str());
  }
}

void updatePhoneRadio() {
  static bool started = false;
  if (settings.phone && !started) {
    if (!BLE.begin(BLE_NAME)) {
      Serial.println("Bluetooth did not start.");
      return;
    }
    started = true;
    BLE.setMTU(517);  // Lets a whole picture fit in one message.
    BLEServer server = BLE.createServer();
    server.onConnect([](BLEServer, const BLEConnInfo &) {
      phonesConnected = phonesConnected + 1;
    });
    server.onDisconnect([](BLEServer, const BLEConnInfo &, uint8_t) {
      phonesConnected = max(0, phonesConnected - 1);
      pairing = false;
      restartAdvertising = true;
    });
    BLESecurity security = BLE.getSecurity();
    security.setIOCapability(BLEIOCapability::DisplayOnly);
    security.setAuthenticationMode(true, true, true);
    security.setRandomPassKey();
    security.regenPassKeyOnConnect(true);
    security.onPassKeyDisplay([](const BLEConnInfo &, uint32_t code) {
      pairingCode = code;
      pairingStartedAt = millis();
      pairing = true;
    });
    security.onAuthenticationComplete([](const BLEConnInfo &, bool) {
      pairing = false;
    });
    BLEService service = server.createService(BLEUUID(BLE_SERVICE_ID));
    BLECharacteristic commands = service.createCharacteristic(
        BLEUUID(BLE_COMMAND_ID), BLEProperty::Write, BLEPermission::WriteOpen);
    // This runs in the Bluetooth task, so the command only goes into a queue.
    commands.onWrite([](BLECharacteristic characteristic, const BLEConnInfo &) {
      char command[COMMAND_SIZE] = "";
      copyText(command, characteristic.getStringValue().c_str(), sizeof(command));
      if (command[0] != TRUSTED_MARK) {
        xQueueSend(phoneCommands, command, 0);
      }
    });
    BLECharacteristic secureCommands = service.createCharacteristic(
        BLEUUID(BLE_SECURE_ID), BLEProperty::Write, BLEPermission::WriteAuthenticated);
    secureCommands.onWrite([](BLECharacteristic characteristic, const BLEConnInfo &phone) {
      char command[COMMAND_SIZE] = "";
      command[0] = TRUSTED_MARK;
      copyText(command + 1, characteristic.getStringValue().c_str(), sizeof(command) - 1);
      if (phone.isEncrypted() && phone.isAuthenticated()) {
        xQueueSend(phoneCommands, command, 0);
      }
    });
    stateCharacteristic = service.createCharacteristic(
        BLEUUID(BLE_STATE_ID), BLEProperty::Read, BLEPermission::ReadOpen);
    stateCharacteristic.setValue("{}");
    screenCharacteristic = service.createCharacteristic(
        BLEUUID(BLE_SCREEN_ID), BLEProperty::Read, BLEPermission::ReadOpen);
    server.start();
    BLE.getAdvertising().addServiceUUID(BLEUUID(BLE_SERVICE_ID));
  }
  if (!started) {
    return;
  }
  if (settings.phone) {
    BLE.startAdvertising();
  } else {
    BLE.stopAdvertising();
  }
}

const char *moodName() {
  if (ringing) {
    return "ringing";
  }
  if (sceneStartedAt != 0 && scene == BLAST_REACTION) {
    return "exploding";
  }
  if (isGhost()) {
    return "ghost";
  }
  if (focusEndsAt != 0) {
    return "studying";
  }
  if (thirsty) {
    return "thirsty";
  }
  if (tumbling) {
    return "flying";
  }
  if (isNapping()) {
    return "asleep";
  }
  if (millis() < dizzyUntil) {
    return "dizzy";
  }
  if (millis() < angryUntil) {
    return "angry";
  }
  if (sceneStartedAt != 0) {
    return "busy";
  }
  if (life.sick) {
    return "sick";
  }
  if (pet.fullness <= 25) {
    return "hungry";
  }
  if (pet.energy <= 25) {
    return "sleepy";
  }
  return pet.joy <= 25                  ? "bored"
         : life.temper == GRUMPY_DAY   ? "grumpy"
         : life.temper == CHEERFUL_DAY ? "cheerful"
                                       : "happy";
}

int focusSecondsLeft() {
  return focusEndsAt == 0 ? 0 : max(0, static_cast<int>(static_cast<int32_t>(focusEndsAt - millis()) / 1000) + 1);
}

int timerSecondsLeft() {
  return timerRunning ? max(0, static_cast<int>(static_cast<int32_t>(timerEndsAt - millis()) / 1000) + 1) : 0;
}

// Poops, sick, ghost and stuffed in one number, because Bluetooth has a limit.
int lifeAsNumber() {
  return life.poops | life.sick << 2 | (isGhost() ? 1 << 4 : 0) | stuffed << 5;
}

String stateAsJson() {
  int moves = 0;  // One bit for each action that has a move.
  for (int action = 0; action < MENU_ITEM_COUNT; action++) {
    moves |= moveMemory.learned[action] << action;
  }
  char text[560];
  snprintf(text, sizeof(text),
           "{\"joy\":%d,\"energy\":%d,\"full\":%d,\"level\":%d,\"xp\":%d,\"xpMax\":%d,"
           "\"best\":%d,\"mood\":\"%s\",\"bright\":%d,\"needs\":%d,\"light\":%d,"
           "\"net\":%d,\"sky\":%d,\"temp\":%d,\"city\":\"%s\","
           "\"id\":\"%s\",\"online\":%d,\"live\":%d,\"screen\":1,"
           "\"moves\":%d,\"learning\":%d,\"teaching\":%d,\"sleep\":%d,"
           "\"free\":%d,\"error\":%d,\"ver\":\"%s\",\"stage\":%d,\"hat\":%d,"
           "\"share\":%d,\"bday\":%d,\"alarm\":%d,\"timer\":%d,\"life\":%d,\"badges\":%lu,"
           "\"focus\":%d,\"water\":%d,\"glasses\":%d,\"green\":%d}",
           pet.joy, pet.energy, pet.fullness, petLevel(), xp % XP_PER_LEVEL, XP_PER_LEVEL,
           bestScore, moodName(), settings.brightness, settings.needs, settings.moodLight,
           static_cast<int>(netStatus), static_cast<int>(outsideSky),
           static_cast<int>(outsideTemperature), netSettings.city, petId, settings.online,
           static_cast<int>(onlineConnected), moves, static_cast<int>(learningPercent),
           currentView == TEACH_VIEW, settings.autoSleep,
           static_cast<int>(ESP.getFreeHeap() / 1024), static_cast<int>(onlineError),
           STARBIE_VERSION, petStage(), settings.hat, settings.share, settings.birthday,
           settings.alarmMinute, timerSecondsLeft(), lifeAsNumber(),
           static_cast<unsigned long>(life.badges), focusSecondsLeft(), settings.waterMinutes,
           life.glasses, settings.green);
  return String(text);
}

// Everybody on the internet can read this one. Keep it to the pet itself.
String publicStateAsJson() {
  char text[280];
  snprintf(text, sizeof(text),
           "{\"on\":1,\"joy\":%d,\"energy\":%d,\"full\":%d,\"level\":%d,\"xp\":%d,"
           "\"xpMax\":%d,\"best\":%d,\"mood\":\"%s\",\"light\":%d,"
           "\"words\":2,\"stage\":%d,\"hat\":%d,\"life\":%d,\"badges\":%lu}",
           pet.joy, pet.energy, pet.fullness, petLevel(), xp % XP_PER_LEVEL, XP_PER_LEVEL,
           bestScore, moodName(), settings.moodLight, petStage(), settings.hat,
           lifeAsNumber(), static_cast<unsigned long>(life.badges));
  return String(text);
}

// Keeps plain characters only, so a text is always safe to show and to send.
void cleanText(char *text) {
  char *to = text;
  for (; *text; text++) {
    if (*text >= ' ' && *text <= '~' && *text != '"' && *text != '\\') {
      *to++ = *text;
    }
  }
  *to = '\0';
}

// Wi-Fi details arrive as "wifi<TAB>network<TAB>password<TAB>city". They are only
// accepted over the USB cable or from a phone that was paired with the code.
void saveWifi(char *details) {
  char *password = strchr(details, '\t');
  char *city = password ? strchr(password + 1, '\t') : nullptr;
  if (!city) {
    return;
  }
  *password++ = '\0';
  *city++ = '\0';
  cleanText(city);
  xSemaphoreTake(netLock, portMAX_DELAY);
  copyText(netSettings.network, details, sizeof(netSettings.network));
  copyText(netSettings.password, password, sizeof(netSettings.password));
  copyText(netSettings.city, city, sizeof(netSettings.city));
  xSemaphoreGive(netLock);
  preferences.putString("ssid", netSettings.network);
  preferences.putString("pass", netSettings.password);
  preferences.putString("city", netSettings.city);
  outsideSky = SKY_UNKNOWN;
  netStatus = netSettings.network[0] ? NET_WORKING : NET_NOT_SET_UP;
  netRefresh = true;
}

// The picture on the website works like a touchscreen. "how" is a letter: tap, hold,
// drag, or swipe, which also has a direction.
void touchPet(int x, int y, char how, int swipeX, int swipeY) {
  const uint32_t now = millis();
  const int size = swollenSize(now);
  const bool onPet = abs(x - (petX + 16)) <= 18 * size / 100 && y >= SCREEN_HEIGHT - 36 * size / 100;
  if (!canAct() || tumbling) {
    return;
  }
  if (how == 's') {  // Throw it!
    if (sceneStartedAt == 0) {
      shakePet();
      tumbleSpeedX = constrain(swipeX * 9.0f, -PHYSICS_MAX_SPEED, PHYSICS_MAX_SPEED);
      tumbleSpeedY = constrain(swipeY * 9.0f, -PHYSICS_MAX_SPEED, PHYSICS_MAX_SPEED);
    }
    return;
  }
  if (how == 'h') {
    openMenu(false);
    funMenu = !onPet;
    return;
  }
  if (how != 't' || sceneStartedAt != 0) {
    return;
  }
  for (int i = 0; i < life.poops; i++) {
    if (y >= 48 && abs(x - (POOP_X[i] + 6)) <= 9) {
      cleanUp();
      return;
    }
  }
  if (!isNapping() && fabsf(x - toyX) <= 9.0f && fabsf(y - toyY) <= 9.0f) {  // Kick the ball.
    toySpeedX = x > toyX ? -170.0f : 170.0f;
    toySpeedY = -230.0f;
    toyFreeUntil = now + 300;
  } else if (onPet && isNapping()) {
    nappingUntil = 0;
    makeAngry("i was SLEEPING!!");
  } else if (onPet) {
    doAction(3);  // Pat it.
  } else if (y < 12) {
    currentView = STATS_VIEW;
  } else if (!isNapping()) {
    walkGoal = constrain(x - 16, 0, PET_FARTHEST_X);
  }
}

void touchScreen(int x, int y, char how, int swipeX, int swipeY) {
  lastActivityAt = millis();
  if (ringing) {
    ringing = NOT_RINGING;
  } else if (currentView == PET_VIEW && thirsty) {
    drinkWater();
  } else if (currentView == PET_VIEW) {
    touchPet(x, y, how, swipeX, swipeY);
  } else if (currentView == GAME_VIEW && !gameOver) {
    touchedX = x;
    touchedUntil = millis() + 700;
  } else if (how == 'd') {
    return;  // Only the game needs to know where your finger is.
  } else if (currentView == FOCUS_VIEW) {
    if (how == 'h') {
      stopFocus();
    }
  } else if (currentView == MENU_VIEW && how != 's') {
    if (abs(x - MENU_CENTER_X) < 12 && abs(y - MENU_CENTER_Y) < 11) {
      currentView = PET_VIEW;  // The circle in the middle closes the menu.
      return;
    }
    const float right = static_cast<float>(x - MENU_CENTER_X) / SCREEN_WIDTH;
    const float down = static_cast<float>(y - MENU_CENTER_Y) / SCREEN_HEIGHT;
    selectedMenuItem = fabsf(right) > fabsf(down) ? (right > 0.0f ? 1 : 3) : (down > 0.0f ? 2 : 0);
    handleButtonOne(how == 'h' ? HOLD_EVENT : TAP_EVENT);
  } else if (how != 't') {
    currentView = PET_VIEW;  // Holding or swiping closes every page.
  } else if (currentView == SETTINGS_VIEW) {
    if (y / 9 < SETTING_COUNT) {
      selectedSetting = y / 9;
      changeSelectedSetting();
    } else {
      currentView = PET_VIEW;
    }
  } else if (currentView == BADGES_VIEW && y < 36) {
    selectedBadge = y < 14 ? (selectedBadge + 1) % BADGE_COUNT : min(x / 16, BADGE_COUNT - 1);
  } else if ((currentView == LEVEL_VIEW && x >= 88) || currentView == GAME_VIEW) {
    handleButtonOne(TAP_EVENT);  // The next hat, or play again.
  } else {
    handleButtonTwo(TAP_EVENT);
  }
}

void runCommand(char *command, bool trusted) {
  if (strcmp(command, "state") == 0) {
    return;
  }
  if (strncmp(command, "wifi\t", 5) == 0) {
    if (trusted) {
      saveWifi(command + 5);
    }
    return;
  }
  if (strncmp(command, "online ", 7) == 0) {
    if (trusted) {  // Only its owner can open Starbie to the internet.
      settings.online = atoi(command + 7) != 0;
      saveSettings();
      netRefresh = true;
    }
    return;
  }

  if (strcmp(command, "update") == 0) {
    updateWanted = updateWanted || trusted;
    return;
  }
  if (strncmp(command, "share ", 6) == 0) {
    if (trusted) {
      settings.share = atoi(command + 6) != 0;
      saveSettings();
    }
    return;
  }
  if (strcmp(command, "cleartop") == 0) {
    if (trusted) {
      memset(topScores, 0, sizeof(topScores));
      saveTopScores();
    }
    return;
  }
  if (strncmp(command, "alarm ", 6) == 0) {
    if (trusted) {
      settings.alarmMinute = constrain(atoi(command + 6), -1, 1439);
      lastAlarmDay = -1;  // It may already have rung today at another time.
      saveSettings();
    }
    return;
  }
  if (strncmp(command, "timer ", 6) == 0) {
    if (trusted) {
      const int minutes = constrain(atoi(command + 6), 0, 600);
      timerRunning = minutes > 0;
      timerEndsAt = millis() + minutes * 60000UL;
    }
    return;
  }
  if (strncmp(command, "focus ", 6) == 0) {
    if (trusted) {
      const int minutes = constrain(atoi(command + 6), 0, 180);
      ringing = NOT_RINGING;
      if (minutes == 0) {
        stopFocus();
      } else {
        if (screenAsleep) {
          wakeScreen();
        }
        startFocus(minutes);
      }
    }
    return;
  }
  if (strncmp(command, "water ", 6) == 0) {
    if (trusted) {
      settings.waterMinutes = constrain(atoi(command + 6), 0, 600);
      lastWaterAt = millis();
      saveSettings();
    }
    return;
  }
  if (strncmp(command, "green ", 6) == 0) {
    if (trusted) {
      settings.green = constrain(atoi(command + 6), 2, 100);
      saveSettings();
      ledTestAt = 0;
      ledTuneUntil = millis() + LED_TUNE_MS;
    }
    return;
  }
  if (strcmp(command, "ledtest") == 0) {
    if (trusted) {
      ledTuneUntil = 0;
      ledTestAt = max(1UL, static_cast<unsigned long>(millis()));
    }
    return;
  }
  if (strncmp(command, "bday ", 5) == 0) {
    if (trusted) {
      settings.birthday = constrain(atoi(command + 5), 0, 1231);
      saveSettings();
    }
    return;
  }

  lastActivityAt = millis();
  if (ringing) {  // Any other command from its owner switches the alarm off first.
    ringing = NOT_RINGING;
    return;
  }
  const bool wasAsleep = screenAsleep;
  if (screenAsleep) {
    wakeScreen();
  }
  if (strncmp(command, "touch ", 6) == 0) {  // "touch 64 32 tap", or "touch 64 32 swipe 20 -9"
    char *rest = command + 6;
    const int x = strtol(rest, &rest, 10);
    const int y = strtol(rest, &rest, 10);
    const char how = *rest == ' ' ? rest[1] : '\0';
    if (trusted && !wasAsleep && strchr("thds", how) && how != '\0') {
      while (*rest == ' ' || isalpha(static_cast<unsigned char>(*rest))) {
        rest++;
      }
      const int swipeX = strtol(rest, &rest, 10);
      const int swipeY = strtol(rest, &rest, 10);
      touchScreen(constrain(x, 0, SCREEN_WIDTH - 1), constrain(y, 0, SCREEN_HEIGHT - 1), how,
                  constrain(swipeX, -127, 127), constrain(swipeY, -63, 63));
    }
    return;
  }
  if (strncmp(command, "press ", 6) == 0) {  // "press 1", or "press 1 hold"
    const ButtonEvent event = strstr(command, "hold") ? HOLD_EVENT : TAP_EVENT;
    if (!trusted || wasAsleep) {
      return;  // Like the real buttons: the press that wakes Starbie does nothing else.
    }
    if (command[6] == '1') {
      handleButtonOne(event);
    } else if (command[6] == '2') {
      handleButtonTwo(event);
    }
    return;
  }
  if (strcmp(command, "forget") == 0) {
    if (trusted) {  // Not for a stranger who happens to be near.
      forgetMoves();
    }
    return;
  }
  if (strncmp(command, "say ", 4) == 0) {
    cleanText(command + 4);
    copyText(sayText, command + 4, sizeof(sayText));
    sayUntil = sayText[0] ? millis() + SAY_MS : 0;
    return;
  }
  if (strncmp(command, "bright ", 7) == 0) {
    settings.brightness = constrain(atoi(command + 7), 0, 2);
    applyBrightness();
    saveSettings();
    return;
  }
  if (strncmp(command, "hat ", 4) == 0) {
    const int hat = constrain(atoi(command + 4), 0, HAT_COUNT - 1);
    if (petLevel() >= HATS[hat].level) {
      settings.hat = hat;
      saveSettings();
    }
    return;
  }
  if (strncmp(command, "sleep ", 6) == 0) {
    settings.autoSleep = constrain(atoi(command + 6), 0, 2);
    saveSettings();
    return;
  }
  if (strncmp(command, "needs ", 6) == 0) {
    settings.needs = atoi(command + 6) != 0;
    saveSettings();
    return;
  }
  if (strncmp(command, "light ", 6) == 0) {
    settings.moodLight = atoi(command + 6) != 0;
    saveSettings();
    return;
  }

  if (thirsty) {  // Whatever you press on the page, it only wants you to drink.
    drinkWater();
    return;
  }
  // Do not interrupt a game, a scene or a flight.
  if (focusEndsAt != 0 || currentView == GAME_VIEW || currentView == TEACH_VIEW || sceneStartedAt != 0 || tumbling) {
    return;
  }
  const char *const names[] = {"nap", "play", "feed", "pet"};  // Same order as MENU_ITEMS.
  for (int i = 0; i < MENU_ITEM_COUNT; i++) {
    if (strcmp(command, names[i]) == 0) {
      doAction(i);
      return;
    }
  }
  const char *const foods[FOOD_COUNT] = {"cookie", "cake", "apple", "chilli", "meds"};  // As in FOODS.
  const bool isFood = strncmp(command, "feed ", 5) == 0;
  if (isFood || strcmp(command, "clean") == 0) {
    int food = isFood ? 0 : FOOD_COUNT;
    while (isFood && food < FOOD_COUNT && strcmp(command + 5, foods[food]) != 0) {
      food++;
    }
    currentView = PET_VIEW;
    if ((isFood && food == FOOD_COUNT) || !canAct()) {
      return;
    }
    if (isFood) {
      feed(food);
    } else {
      cleanUp();
    }
    return;
  }
  if (strncmp(command, "teach ", 6) == 0) {
    for (int i = 0; i < MENU_ITEM_COUNT; i++) {
      if (strcmp(command + 6, names[i]) == 0) {
        startTeaching(i);
      }
    }
    return;
  }
  if (strcmp(command, "shake") == 0) {
    currentView = PET_VIEW;
    shakePet();
    if (!tumbling) {
      return;
    }
    tumbleSpeedX = random(0, 2) ? PHYSICS_MAX_SPEED : -PHYSICS_MAX_SPEED;
    tumbleSpeedY = -PHYSICS_MAX_SPEED;
  }
}

// Reads things like "sh1t" and "s h i t" as the word they mean.
bool isFriendly(const char *text) {
  char lower[24];
  char letters[24];
  int length = 0;
  int digits = 0;
  size_t at = 0;
  for (; text[at] && at < sizeof(lower) - 1; at++) {
    char letter = tolower(static_cast<unsigned char>(text[at]));
    lower[at] = letter;
    digits += letter >= '0' && letter <= '9';
    const char *const lookAlikes = "013457@$!";
    const char *const means = "oieastasi";
    const char *const found = strchr(lookAlikes, letter);
    letter = found ? means[found - lookAlikes] : letter;
    if (letter >= 'a' && letter <= 'z') {
      letters[length++] = letter;
    }
  }
  lower[at] = '\0';
  letters[length] = '\0';
  for (const char *word : RUDE_WORDS) {
    if (strstr(letters, word)) {
      return false;
    }
  }
  for (const char *sign : LINK_SIGNS) {
    if (strstr(lower, sign)) {
      return false;
    }
  }
  return digits < 7;  // That many could be a phone number.
}

void updateOnline() {
  static uint32_t lastVisitAt = 0;
  OnlineCommand command;
  while (onlineCommands && xQueueReceive(onlineCommands, &command, 0) == pdTRUE) {
    const uint32_t now = millis();
    if (command.number > ONLINE_COMMAND_COUNT) {
      static uint32_t lastScoreAt = 0;
      if (settings.online && now - lastScoreAt >= 1000) {
        lastScoreAt = now;
        if (addTopScore(command.text) && currentView == PET_VIEW && !screenAsleep) {
          snprintf(sayText, sizeof(sayText), "%s got %d!", topScores[0].name, topScores[0].score);
          sayUntil = now + SAY_MS;
        }
      }
      continue;
    }
    if (!settings.online || ringing || thirsty || focusEndsAt != 0 || now - lastVisitAt < ONLINE_COOLDOWN_MS ||
        currentView != PET_VIEW || sceneStartedAt != 0 || tumbling ||
        (screenAsleep && putToSleepByHand)) {
      continue;  // Visitors never interrupt the person holding Starbie.
    }
    if (command.number >= ONLINE_COMMAND_COUNT) {
      cleanText(command.text);
      if (command.text[0] != '\0' && isFriendly(command.text)) {
        lastVisitAt = now;
        char say[26] = "say ";
        copyText(say + 4, command.text, sizeof(say) - 4);
        runCommand(say, false);
      }
      continue;
    }
    lastVisitAt = now;
    char text[8];
    copyText(text, ONLINE_COMMANDS[command.number], sizeof(text));
    byVisitor = true;
    spoke = false;
    runCommand(text, false);
    if (!spoke) {
      say(ONLINE_THANKS[command.number]);
    }
    byVisitor = false;
  }

  static uint32_t lastPublishAt = 0;
  static String lastState;
  const esp_mqtt_client_handle_t client = onlineClient;
  if (client && onlineConnected && millis() - lastPublishAt >= 1000) {
    const String state = publicStateAsJson();
    if (state != lastState || millis() - lastPublishAt >= ONLINE_STATE_MS) {
      lastPublishAt = millis();
      lastState = state;
      // This only puts the message in line, so drawing never has to wait for it.
      esp_mqtt_client_enqueue(client, stateTopic, state.c_str(), 0, 0, 1, true);
    }
  }
  if (client && onlineConnected && publishTop) {
    publishTop = false;
    esp_mqtt_client_enqueue(client, topTopic, topScoresAsJson().c_str(), 0, 0, 1, true);
  }

  // The real screen, for visitors. An unchanged picture is only sent now and then.
  static uint32_t lastPictureAt = 0;
  static uint32_t lastPicture = 0;
  static uint32_t lastSentAt = 0;
  if (settings.share && client && onlineConnected && visitorSeenAt != 0 &&
      millis() - visitorSeenAt < 50000 && millis() - lastPictureAt >= ONLINE_PICTURE_MS) {
    lastPictureAt = millis();
    const size_t size = packPicture(pictureBuffer, sizeof(pictureBuffer));
    uint32_t hash = 2166136261UL;
    for (size_t i = 0; i < size; i++) {
      hash = (hash ^ pictureBuffer[i]) * 16777619UL;
    }
    if (size > 0 && (hash != lastPicture || millis() - lastSentAt >= 3000)) {
      lastPicture = hash;
      lastSentAt = millis();
      esp_mqtt_client_enqueue(client, screenTopic, reinterpret_cast<const char *>(pictureBuffer), size, 0, 0, true);
    }
  }
}

void updateRemote() {
  updateOnline();
  if (pairing) {
    lastActivityAt = millis();
    if (screenAsleep) {
      wakeScreen();
    }
    if (millis() - pairingStartedAt >= PAIRING_CODE_MS) {
      pairing = false;
    }
  }
  char command[COMMAND_SIZE];
  while (phoneCommands && xQueueReceive(phoneCommands, command, 0) == pdTRUE) {
    if (settings.phone) {
      const bool trusted = command[0] == TRUSTED_MARK;
      runCommand(trusted ? command + 1 : command, trusted);
    }
  }

  static char line[COMMAND_SIZE];
  static size_t length = 0;
  while (Serial.available() > 0) {
    const char letter = Serial.read();
    if (letter == '\n') {
      line[length] = '\0';
      if (strcmp(line, "screen") == 0) {
        sendPictureOverUsb();
      } else if (length > 0 && length < sizeof(line) - 1) {
        runCommand(line, true);
        Serial.print("@");  // The web page looks for lines that start with @.
        Serial.println(stateAsJson().c_str());
      }
      length = 0;
    } else if (letter != '\r' && length < sizeof(line) - 1) {
      line[length++] = letter;
    }
  }

  static uint32_t lastStateAt = 0;
  if (phonesConnected > 0 && millis() - lastStateAt >= 500) {
    lastStateAt = millis();
    stateCharacteristic.setValue(stateAsJson());
  }
  static uint32_t lastPictureAt = 0;
  if (phonesConnected > 0 && millis() - lastPictureAt >= BLE_SCREEN_MS) {
    lastPictureAt = millis();
    const size_t size = packPicture(pictureBuffer, BLE_PICTURE_SIZE);
    if (size > 0) {
      screenCharacteristic.setValue(pictureBuffer, size);
    }
  }
  if (restartAdvertising && settings.phone) {
    restartAdvertising = false;
    BLE.startAdvertising();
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
  } else if (selectedSetting == 3) {
    settings.moodLight = !settings.moodLight;
  } else if (selectedSetting == 4) {
    settings.phone = !settings.phone;
    updatePhoneRadio();
  } else {
    settings.online = !settings.online;
    netRefresh = true;
  }
  saveSettings();
}

// Button 1 does things. Tap it for the pet menu, and hold it for everything else.
void handleButtonOne(ButtonEvent event) {
  if (currentView == TEACH_VIEW || currentView == FOCUS_VIEW) {
    return;
  }
  if (event == HOLD_EVENT) {
    if (currentView == PET_VIEW) {
      openMenu(false);
      funMenu = true;
    } else if (currentView == MENU_VIEW && selectedMenuItem != -1 && !foodMenu && !funMenu) {
      startTeaching(selectedMenuItem);
    }
    return;
  }
  if (currentView == MENU_VIEW) {
    chooseMenuItem();
  } else if (currentView == LEVEL_VIEW) {  // Try on the next hat.
    do {
      settings.hat = (settings.hat + 1) % HAT_COUNT;
    } while (petLevel() < HATS[settings.hat].level);
    saveSettings();
  } else if (currentView == BADGES_VIEW) {
    selectedBadge = (selectedBadge + 1) % BADGE_COUNT;
  } else if (currentView == GAME_VIEW) {
    if (gameOver) {
      startGame();
    }
  } else if (currentView == SETTINGS_VIEW) {
    changeSelectedSetting();
  } else if (currentView == PET_VIEW) {
    openMenu(false);
  } else {
    currentView = PET_VIEW;
  }
}

// Button 2 shows things, and always brings you back to Starbie: tap it once more, or
// hold it on any page.
void handleButtonTwo(ButtonEvent event) {
  if (currentView == FOCUS_VIEW) {
    if (event == HOLD_EVENT) {
      stopFocus();
    }
  } else if (event == HOLD_EVENT) {
    selectedSetting = 0;
    currentView = currentView == PET_VIEW ? SETTINGS_VIEW : PET_VIEW;
  } else if (currentView == SETTINGS_VIEW) {
    selectedSetting = (selectedSetting + 1) % SETTING_COUNT;
  } else if (currentView == PET_VIEW) {
    currentView = STATS_VIEW;
  } else if (currentView == STATS_VIEW) {
    currentView = LEVEL_VIEW;
  } else {
    currentView = PET_VIEW;
  }
}

// Pages that nobody is looking at any more close by themselves.
void goHome() {
  const bool page = currentView == STATS_VIEW || currentView == LEVEL_VIEW || currentView == TOP_VIEW ||
                    currentView == BADGES_VIEW || currentView == SETTINGS_VIEW ||
                    currentView == MENU_VIEW || (currentView == GAME_VIEW && gameOver);
  if (page && buttonOne.stableState == HIGH && buttonTwo.stableState == HIGH && millis() - lastActivityAt >= GO_HOME_MS) {
    currentView = PET_VIEW;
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

  if (ringing) {
    if ((oneDown && !buttonOne.handled) || (twoDown && !buttonTwo.handled)) {
      ringing = NOT_RINGING;
      buttonOne.handled = true;
      buttonTwo.handled = true;
    }
    return;
  }

  if (screenAsleep) {
    if ((oneDown && !buttonOne.handled) || (twoDown && !buttonTwo.handled)) {
      wakeScreen();
      buttonOne.handled = true;  // The press that wakes Starbie does nothing else.
      buttonTwo.handled = true;
    }
    return;
  }

  if (thirsty && currentView == PET_VIEW) {  // Any button means that you drank something.
    if ((oneDown && !buttonOne.handled) || (twoDown && !buttonTwo.handled)) {
      buttonOne.handled = true;
      buttonTwo.handled = true;
      drinkWater();
    }
    return;
  }

  // Both buttons together switch the screen off.
  if (oneDown && twoDown && !buttonOne.handled && !buttonTwo.handled) {
    buttonOne.handled = true;
    buttonTwo.handled = true;
    sleepScreen(true);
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

// One heart floats up on each side of the pet, over and over.
void drawSideHearts(uint32_t age, int x, int y) {
  const int leftY = y + 14 - static_cast<int>(age % 900) * 18 / 900;
  const int rightY = y + 14 - static_cast<int>((age + 450) % 900) * 18 / 900;
  const int belly = 16 * (swollenSize(millis()) - 100) / 100;
  if (x - belly >= 9) {
    drawHeart(x - belly - 5, leftY);
  }
  if (x + belly <= PET_FARTHEST_X - 9) {
    drawHeart(x + belly + 36, rightY);
  }
}

void drawSleepZs(uint32_t now, int x, int y) {
  // The Zs float upward, then loop back down while the pet is napping.
  const int rise = static_cast<int>((now / 300UL) % 15UL);
  if (petStage() == 2) {  // Grown-ups snore loudly.
    printAt(min(x + 24, SCREEN_WIDTH - 12), y - 10 - rise / 2, (now / 900) % 2 == 0 ? "Z" : "z", 2);
    return;
  }
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(x + 23, y - 2 - rise);
  display.print("z");
  display.setCursor(x + 28, y - 8 - rise / 2);
  display.print("z");
}

enum PetFace {
  NORMAL_FACE,
  HAPPY_FACE,
  SLEEPING_FACE,
  SAD_FACE,
  OPEN_FACE,       // Mouth wide open.
  CHEWING_FACE,
  YAWNING_FACE,
  ANGRY_FACE,
  DIZZY_FACE,      // X eyes and a wobbly mouth.
  SICK_FACE,       // Half-closed eyes and a thermometer.
};

void drawPetEye(int x, int y, int face, bool blinking) {
  if (face == DIZZY_FACE) {
    display.drawLine(x - 2, y - 2, x + 2, y + 2, SSD1306_WHITE);
    display.drawLine(x - 2, y + 2, x + 2, y - 2, SSD1306_WHITE);
  } else if (face == HAPPY_FACE) {  // ^
    display.drawLine(x - 2, y + 1, x, y - 1, SSD1306_WHITE);
    display.drawLine(x, y - 1, x + 2, y + 1, SSD1306_WHITE);
  } else if (face == SLEEPING_FACE || face == YAWNING_FACE) {  // closed and curved down
    display.drawPixel(x - 2, y, SSD1306_WHITE);
    display.drawFastHLine(x - 1, y + 1, 3, SSD1306_WHITE);
    display.drawPixel(x + 2, y, SSD1306_WHITE);
  } else if (face == SICK_FACE) {
    display.drawFastHLine(x - 2, y - 1, 5, SSD1306_WHITE);
    display.fillRect(x - 1, y, 2, 2, SSD1306_WHITE);
  } else if (blinking) {
    display.drawFastHLine(x - 1, y + 1, 3, SSD1306_WHITE);
  } else {
    display.fillRect(x - 1, y - 2, 3, 5, SSD1306_WHITE);
    display.drawPixel(x + 1, y - 1, SSD1306_BLACK);  // a tiny shine
  }
}

void drawPetFace(int bodyX, int bodyY, int face, uint32_t now) {
  const bool baby = petStage() == 0;
  const int x = bodyX + 15 + petFacing * (baby ? 1 : 2);  // The face looks where Starbie walks.
  const int y = bodyY + (baby ? 21 : 18);
  const int eyes = baby ? 4 : 5;
  const bool blinking = now % 3400 < 140;
  drawPetEye(x - eyes, y, face, blinking);
  drawPetEye(x + eyes, y, face, blinking);
  if (face == ANGRY_FACE) {  // Eyebrows that slope down to the middle: \ /
    for (int row = 0; row < 2; row++) {
      display.drawLine(x - 8, y - 6 + row, x - 3, y - 3 + row, SSD1306_WHITE);
      display.drawLine(x + 8, y - 6 + row, x + 3, y - 3 + row, SSD1306_WHITE);
    }
    display.drawLine(x - 2, y + 6, x, y + 4, SSD1306_WHITE);
    display.drawLine(x, y + 4, x + 2, y + 6, SSD1306_WHITE);
    return;
  }
  if (face == SAD_FACE) {
    display.drawPixel(x - 1, y + 5, SSD1306_WHITE);
    display.drawPixel(x, y + 4, SSD1306_WHITE);
    display.drawPixel(x + 1, y + 5, SSD1306_WHITE);
  } else if (face == SLEEPING_FACE) {
    display.drawFastHLine(x, y + 4, 2, SSD1306_WHITE);
  } else if (face == OPEN_FACE) {
    display.fillCircle(x + petFacing, y + 5, 2, SSD1306_WHITE);
  } else if (face == YAWNING_FACE) {
    display.drawCircle(x, y + 5, 2, SSD1306_WHITE);
  } else if (face == CHEWING_FACE) {
    display.drawFastHLine(x - 2, y + 4, 5, SSD1306_WHITE);
  } else if (face == DIZZY_FACE || face == SICK_FACE) {
    if (face == SICK_FACE) {
      display.drawLine(x + 2, y + 5, x + 9, y + 1, SSD1306_WHITE);
      display.fillRect(x + 9, y - 1, 3, 3, SSD1306_WHITE);
    }
    display.drawLine(x - 3, y + 6, x - 1, y + 4, SSD1306_WHITE);
    display.drawLine(x - 1, y + 4, x + 1, y + 6, SSD1306_WHITE);
    display.drawLine(x + 1, y + 6, x + 3, y + 4, SSD1306_WHITE);
  } else {
    display.drawPixel(x - 2, y + 3, SSD1306_WHITE);
    display.drawPixel(x - 1, y + 4, SSD1306_WHITE);
    display.drawPixel(x, y + 3, SSD1306_WHITE);
    display.drawPixel(x + 1, y + 4, SSD1306_WHITE);
    display.drawPixel(x + 2, y + 3, SSD1306_WHITE);
  }
}

void drawPetFeet(int bodyX, int bodyY, bool walking, uint32_t now) {
  // The feet take turns lifting by one pixel while Starbie walks.
  const bool step = (now / 160) % 2 == 0;
  if (petStage() == 0) {
    display.fillRect(bodyX + 9, bodyY + 29 - (walking && step), 5, 3, SSD1306_WHITE);
    display.fillRect(bodyX + 18, bodyY + 29 - (walking && !step), 5, 3, SSD1306_WHITE);
    return;
  }
  display.fillRoundRect(bodyX + 8, bodyY + 28 - (walking && step), 6, 4, 1, SSD1306_WHITE);
  display.fillRoundRect(bodyX + 18, bodyY + 28 - (walking && !step), 6, 4, 1, SSD1306_WHITE);
}

const int PET_GROUND_Y = SCREEN_HEIGHT - PET_SPRITE_HEIGHT;

void drawScarf(int x, int y, uint32_t now) {
  display.fillRect(x + 3, y + 24, 26, 2, SSD1306_WHITE);
  display.drawFastHLine(x + 5, y + 26, 22, SSD1306_WHITE);
  display.drawFastHLine(x + 5, y + 27, 22, SSD1306_BLACK);
  for (int i = 0; i < 3; i++) {
    display.drawFastHLine(x + 7 + i * 6, y + 25, 2, SSD1306_BLACK);
  }
  // The end hangs down on the side that Starbie is walking away from.
  const int end = petFacing > 0 ? x + 4 : x + 21;
  const int sway = (now / 300) % 2;
  display.fillRect(end, y + 26, 7, 6, SSD1306_BLACK);
  display.fillRect(end + 1, y + 26, 5, 5, SSD1306_WHITE);
  for (int i = 0; i < 3; i++) {
    display.drawPixel(end + 1 + i * 2 + (sway && i < 2), y + 31, SSD1306_WHITE);
  }
}

void drawHat(int x, int y, int number, bool baby) {
  const Hat &hat = HATS[number];
  const int top = y + (baby ? 12 : 9) - hat.height - (baby ? hat.babyUp : hat.up);
  const int left = x + 16 - hat.width / 2 + hat.right;
  if (baby) {
    display.fillRect(x + 12, y + 6, 8, 5, SSD1306_BLACK);  // The sprout makes room.
  }
  for (int row = 0; row < hat.height; row++) {
    const uint32_t bits = HAT_ROWS[number][row];
    if (bits == 0) {
      continue;
    }
    // A black edge keeps the hat apart from the ears.
    const int first = __builtin_ctz(bits);
    const int last = 31 - __builtin_clz(bits);
    display.drawFastHLine(left + first - 1, top + row, last - first + 3, SSD1306_BLACK);
    for (int i = first; i <= last; i++) {
      if (bits >> i & 1) {
        display.drawPixel(left + i, top + row, SSD1306_WHITE);
      }
    }
  }
}

// The hat for right now: the chosen one, or a party hat on a birthday.
int currentHat() {
  if (!wearHat) {
    return 0;
  }
  const char *const greeting = todaysGreeting();
  return greeting && strcmp(greeting, "happy birthday!") == 0 ? 3 : settings.hat;
}

void drawStarbie(int x, int y, int face, bool walking, uint32_t now) {
  if (stuffed > 0 && wearHat && currentView == PET_VIEW && !ringing) {  // Big in every scene.
    const int size = swollenSize(now);
    drawSwollenStarbie(x, PET_GROUND_Y - y, size, size - 5, face, walking, now);
    return;
  }
  if (currentView == PET_VIEW && !ringing) {  // The other pages only show its picture.
    lastDrawnPetX = x;
  }
  const int stage = petStage();
  const int hat = currentHat();
  display.drawBitmap(x, y, stage == 0 ? BABY_SPRITE : hat || plainHead ? PLAIN_SPRITE : PET_SPRITE,
                     PET_SPRITE_WIDTH, PET_SPRITE_HEIGHT, SSD1306_WHITE);
  drawPetFace(x, y, face, now);
  drawPetFeet(x, y, walking, now);
  if (stage == 2) {
    drawScarf(x, y, now);
  }
  if (hat) {
    drawHat(x, y, hat, stage == 0);
  }
}

// How high a hop is right now. Progress goes from 0 (take-off) to 1 (landing).
int hopHeight(float progress, int height) {
  return progress <= 0.0f || progress >= 1.0f ? 0
                                              : static_cast<int>(sinf(progress * PI) * height);
}

void drawFood(int x, int y, int bites) {
  const int radius = 7;
  if (eatenFood == APPLE) {
    display.fillCircle(x - 2, y + 1, 5, SSD1306_WHITE);
    display.fillCircle(x + 2, y + 1, 5, SSD1306_WHITE);
    display.drawLine(x, y - 3, x + 1, y - 7, SSD1306_WHITE);  // stem
    display.fillRect(x + 2, y - 6, 3, 2, SSD1306_WHITE);      // leaf
    display.drawFastVLine(x - 4, y - 1, 3, SSD1306_BLACK);    // shine
  } else if (eatenFood == CHILLI) {
    display.fillTriangle(x - 7, y - 3, x - 5, y + 4, x + 7, y + 5, SSD1306_WHITE);
    display.fillCircle(x - 5, y - 1, 3, SSD1306_WHITE);
    display.drawLine(x - 6, y - 4, x - 3, y - 7, SSD1306_WHITE);
  } else if (eatenFood == CAKE) {
    display.fillRect(x - 7, y - 1, 15, 9, SSD1306_WHITE);
    display.drawFastHLine(x - 7, y + 3, 15, SSD1306_BLACK);   // cream
    display.fillRect(x - 1, y - 5, 2, 4, SSD1306_WHITE);      // candle
    display.drawPixel(x - (millis() / 150) % 2, y - 7, SSD1306_WHITE);
  } else if (eatenFood == MEDICINE) {
    display.drawRoundRect(x - 7, y - 1, 15, 8, 4, SSD1306_WHITE);
    display.fillRoundRect(x - 7, y - 1, 8, 8, 4, SSD1306_WHITE);
  } else {
    display.fillCircle(x, y, radius, SSD1306_WHITE);
    display.fillRect(x - 3, y - 4, 2, 2, SSD1306_BLACK);  // chocolate chips
    display.fillRect(x + 2, y - 2, 2, 2, SSD1306_BLACK);
    display.fillRect(x - 2, y + 2, 2, 2, SSD1306_BLACK);
    display.fillRect(x + 3, y + 3, 2, 2, SSD1306_BLACK);
  }
  if (bites == 0) {
    return;
  }
  // Rub out the eaten side, then two round tooth marks.
  const int eaten = (radius * 2 + 1) * bites / COOKIE_BITES;
  const int left = petFacing > 0 ? x - radius : x + radius + 1 - eaten;
  const int edge = petFacing > 0 ? left + eaten - 1 : left;
  display.fillRect(left, y - radius, eaten, radius * 2 + 1, SSD1306_BLACK);
  display.fillCircle(edge, y - 3, 2, SSD1306_BLACK);
  display.fillCircle(edge, y + 3, 2, SSD1306_BLACK);
}

// FEED: the food drops in, Starbie eats it bite by bite, then hops for joy.
void drawEatScene(uint32_t age, uint32_t now) {
  const int belly = 16 * (swollenSize(now) - 100) / 100;
  const int cookieX = petX + 16 + petFacing * (24 + belly);
  const int cookieGroundY = SCREEN_HEIGHT - 8;

  if (age < COOKIE_DROP_MS) {
    const float fall = age / 450.0f;
    int cookieY = cookieGroundY;
    if (fall < 1.0f) {
      cookieY = -8 + static_cast<int>(fall * fall * (cookieGroundY + 8));
    } else {
      cookieY -= hopHeight((age - 450) / 250.0f, 6);
    }
    drawFood(cookieX, cookieY, 0);
    drawStarbie(petX, PET_GROUND_Y, OPEN_FACE, false, now);
    return;
  }

  const uint32_t eatingAge = age - COOKIE_DROP_MS;
  const int bite = eatingAge / COOKIE_BITE_MS;
  if (bite < COOKIE_BITES) {
    const uint32_t biteAge = eatingAge % COOKIE_BITE_MS;
    const bool bitten = biteAge >= 200;
    const int lean = biteAge < 300 ? hopHeight(biteAge / 300.0f, 4) : 0;
    drawFood(cookieX, cookieGroundY, bite + (bitten ? 1 : 0));
    if (bitten) {  // Crumbs fly up and fall down.
      const int crumbAge = (biteAge - 200) / 40;
      const int crumbX = petX + 16 + petFacing * (17 + belly + bite * 3);
      const int crumbY = cookieGroundY - 6 - crumbAge * 2 + crumbAge * crumbAge / 2;
      display.drawPixel(crumbX + crumbAge, crumbY, SSD1306_WHITE);
      display.drawPixel(crumbX - crumbAge, crumbY - 1, SSD1306_WHITE);
      display.drawPixel(crumbX + crumbAge / 2, crumbY - 4, SSD1306_WHITE);
    }
    const bool mouthOpen = !bitten || (biteAge / 100) % 2 == 1;
    drawStarbie(petX + petFacing * (bite * 3 + lean), PET_GROUND_Y,
                mouthOpen ? OPEN_FACE : CHEWING_FACE, false, now);
    return;
  }

  const uint32_t happyAge = eatingAge - static_cast<uint32_t>(COOKIE_BITE_MS) * COOKIE_BITES;
  const int x = petX + petFacing * (COOKIE_BITES - 1) * 3;
  if (eatenFood == MEDICINE || aboutToBlast) {  // Bleh!
    drawStarbie(x + ((now / 80) % 2), PET_GROUND_Y, DIZZY_FACE, false, now);
    return;
  }
  if (eatenFood == CHILLI) {  // It breathes fire until its mouth has cooled down.
    drawStarbie(x + ((now / 60) % 2), PET_GROUND_Y, OPEN_FACE, false, now);
    const int mouthX = x + 16 + petFacing * (14 + belly);
    for (int i = 0; i < 9; i++) {
      const int flicker = (now / 40 + i * 5) % 5;
      const int flameX = mouthX + petFacing * (i * 5 + flicker);
      const int flameY = PET_GROUND_Y + 22 - i / 2 + flicker - 2;
      if (happyAge > static_cast<uint32_t>(i * 60)) {
        display.fillCircle(flameX, flameY, 1 + i / 2, SSD1306_WHITE);
        display.fillCircle(flameX - petFacing, flameY, i / 3, SSD1306_BLACK);
      }
    }
    return;
  }
  const int hop = hopHeight((happyAge % 500) / 500.0f, PET_HOP_HEIGHT);
  drawStarbie(x, PET_GROUND_Y - hop, HAPPY_FACE, false, now);
  if (petStage() == 2 && stuffed == 0) {  // Grown-ups don't get hearts in their eyes. They burp.
    printAt(constrain(x + (petFacing > 0 ? 34 : -26), 0, SCREEN_WIDTH - 24), PET_GROUND_Y - 2 - happyAge / 90, "burp");
    return;
  }
  drawSideHearts(happyAge, x, PET_GROUND_Y);
}

// Turns a distance that only grows into a walk back and forth across the screen.
float backAndForth(float distance) {
  distance = fmodf(distance, PET_FARTHEST_X * 2.0f);
  return distance <= PET_FARTHEST_X ? distance : PET_FARTHEST_X * 2.0f - distance;
}

void drawBall(int x, int y) {
  display.fillCircle(x, y, 4, SSD1306_WHITE);
  display.drawFastHLine(x - 3, y + 1, 7, SSD1306_BLACK);  // a stripe
  display.drawPixel(x - 1, y - 2, SSD1306_BLACK);         // a little shine
  display.drawPixel(x - 2, y - 1, SSD1306_BLACK);
}

// PLAY: Starbie chases a bouncing ball, jumps over it when it comes back from
// the wall, and finishes by bouncing it on its head.
void drawChaseScene(uint32_t age, uint32_t now) {
  const uint32_t chaseAge = min(age, static_cast<uint32_t>(BALL_CHASE_MS));
  // Only the first direction matters here; petFacing changes during the chase.
  const bool startedRight = petX <= PET_FARTHEST_X / 2;
  const float distance = (startedRight ? petX : PET_FARTHEST_X * 2 - petX) +
                         chaseAge * BALL_CHASE_SPEED;
  const int x = static_cast<int>(backAndForth(distance));
  const float ballTravel = backAndForth(distance + 35.0f);  // The ball stays ahead.
  const int ballX = 5 + static_cast<int>(ballTravel * (SCREEN_WIDTH - 10) / PET_FARTHEST_X);
  petFacing = fmodf(distance, PET_FARTHEST_X * 2.0f) < PET_FARTHEST_X ? 1 : -1;

  // The ball and the pet always meet shortly before the pet reaches a wall.
  const float toWall = PET_FARTHEST_X - fmodf(distance, PET_FARTHEST_X);
  const float leap = toWall < 46.0f && age < BALL_CHASE_MS
                         ? sinf(constrain((46.0f - toWall) / 60.0f, 0.0f, 1.0f) * PI)
                         : 0.0f;
  const float bounce = fabsf(sinf(chaseAge / 150.0f)) * 14.0f * (1.0f - leap);
  const int ballY = SCREEN_HEIGHT - 5 - static_cast<int>(bounce);

  if (age < BALL_CHASE_MS) {
    drawBall(ballX, ballY);
    drawStarbie(x, PET_GROUND_Y - static_cast<int>(leap * 22.0f),
                leap > 0.0f ? HAPPY_FACE : NORMAL_FACE, leap == 0.0f, now);
    return;
  }

  const uint32_t headerAge = age - BALL_CHASE_MS;
  const int headX = x + 15;
  const int headY = PET_GROUND_Y - 4;
  if (headerAge < 300) {  // The ball flies up onto its head.
    const float progress = headerAge / 300.0f;
    drawStarbie(x, PET_GROUND_Y, OPEN_FACE, false, now);
    drawBall(ballX + static_cast<int>((headX - ballX) * progress),
             ballY + static_cast<int>((headY - ballY) * progress) - hopHeight(progress, 14));
    return;
  }
  const float beat = ((headerAge - 300) % 400) / 400.0f;
  const int nudge = beat < 0.2f ? hopHeight(beat / 0.2f, 3) : 0;
  drawStarbie(x, PET_GROUND_Y - nudge, HAPPY_FACE, false, now);
  drawBall(headX, headY - nudge - hopHeight(beat, 18));
}

void drawHand(int x, int y) {
  // A black copy underneath keeps the hand separate from the pet.
  display.fillRect(x - 6, y - 52, 13, 44, SSD1306_BLACK);
  display.fillRoundRect(x - 12, y - 10, 23, 13, 4, SSD1306_BLACK);
  display.fillRect(x - 4, y - 52, 9, 40, SSD1306_WHITE);         // arm
  display.drawFastHLine(x - 5, y - 13, 11, SSD1306_WHITE);       // sleeve edge
  display.drawFastHLine(x - 4, y - 11, 9, SSD1306_BLACK);
  display.fillRoundRect(x - 7, y - 10, 15, 9, 3, SSD1306_WHITE);  // palm
  display.fillRoundRect(x - 11, y - 6, 6, 4, 1, SSD1306_WHITE);  // thumb
  for (int finger = 0; finger < 3; finger++) {
    display.drawFastVLine(x - 3 + finger * 4, y - 4, 5, SSD1306_BLACK);
  }
  display.drawFastHLine(x - 5, y - 1, 12, SSD1306_WHITE);        // fingertips
}

// PET: a hand comes down and strokes Starbie's head from side to side.
void drawPatScene(uint32_t age, uint32_t now) {
  const uint32_t leavingAt = PAT_DURATION_MS - 400;
  float away = 0.0f;  // 1 is off the screen, 0 is on Starbie's head.
  if (age < 400) {
    away = 1.0f - age / 400.0f;
  } else if (age > leavingAt) {
    away = (age - leavingAt) / 400.0f;
  }
  const bool stroking = away == 0.0f;
  const float stroke = stroking ? sinf((age - 400) / 160.0f) : 0.0f;
  const int x = constrain(petX + static_cast<int>(stroke * 1.6f), 0, PET_FARTHEST_X);
  const int bounce = petStage() == 0 && stroking ? hopHeight((age % 400) / 400.0f, 3) : 0;
  const int y = PET_GROUND_Y + (stroking ? 1 : 0) - bounce;  // Pressed down a tiny bit.
  drawStarbie(x, y, age < 300 ? NORMAL_FACE : HAPPY_FACE, false, now);
  lastDrawnPetX = petX;
  if (age > 400) {
    drawSideHearts(age - 400, x, PET_GROUND_Y);
  }
  drawHand(petX + 15 + static_cast<int>(stroke * 6.0f),
           PET_GROUND_Y + 3 + (petStage() == 0 ? 4 : 0) - 32 * (swollenSize(now) - 100) / 100 - static_cast<int>(away * 42.0f));
}

// A thought bubble with a little film in it. Which ones it gets changes every nap.
void drawDream(int number, uint32_t now) {
  const uint32_t nap = nappingUntil / 1000;
  dream = (nap + number) % DREAM_COUNT;
  const bool onRight = petX > PET_FARTHEST_X / 2;
  const int x = onRight ? max(73, petX) : min(55, petX + 32);  // The middle of the bubble
  const int y = 14;
  const int headX = petX + 16 + (onRight ? -4 : 4);
  display.fillRoundRect(x - 27, y - 14, 54, 28, 12, SSD1306_BLACK);
  display.drawRoundRect(x - 26, y - 13, 52, 26, 11, SSD1306_WHITE);
  display.fillRect(headX - 3, 27, 7, 4, SSD1306_BLACK);
  display.drawCircle(headX, 29, 2, SSD1306_WHITE);
  const int phase = now / 100;
  if (dream == COOKIE_DREAM) {  // It rains cookies.
    for (int i = 0; i < 3; i++) {
      const int fall = (phase + i * 6) % 18;
      const int cookieX = x - 14 + i * 14;
      display.fillCircle(cookieX, y - 8 + fall, 3, SSD1306_WHITE);
      display.drawPixel(cookieX - 1, y - 9 + fall, SSD1306_BLACK);
      display.drawPixel(cookieX + 1, y - 7 + fall, SSD1306_BLACK);
    }
  } else if (dream == STAR_DREAM) {  // It flies past the stars with a cape.
    for (int i = 0; i < 5; i++) {
      display.drawPixel(x + 20 - (phase * 2 + i * 9) % 41, y - 9 + i * 4, SSD1306_WHITE);
    }
    const int up = static_cast<int>(sinf(now / 300.0f) * 3.0f);
    display.fillTriangle(x - 14, y - 3 + up, x - 14, y + 4 + up, x - 2, y + up, SSD1306_WHITE);
    display.fillCircle(x + 3, y + up, 5, SSD1306_WHITE);
    display.fillRect(x + 4, y - 2 + up, 2, 2, SSD1306_BLACK);
  } else if (dream == LOVE_DREAM) {
    drawHeart(x, y - 3 + (phase / 4) % 2);
    drawHeart(x - 14, y - 6 + (phase / 3) % 3);
    drawHeart(x + 14, y + 1 - (phase / 3) % 3);
  } else if (dream == ALIEN_DREAM) {
    const int side = static_cast<int>(sinf(now / 500.0f) * 6.0f);
    display.drawCircle(x + side, y - 3, 4, SSD1306_WHITE);
    display.fillRoundRect(x - 9 + side, y - 2, 19, 5, 2, SSD1306_WHITE);
    display.drawLine(x - 4 + side, y + 4, x - 7 + side, y + 10, SSD1306_WHITE);
    display.drawLine(x + 4 + side, y + 4, x + 7 + side, y + 10, SSD1306_WHITE);
  } else if (dream == OCEAN_DREAM) {
    const int swim = static_cast<int>(sinf(now / 600.0f) * 7.0f);
    const int tail = (phase / 2) % 2 * 2;
    display.fillCircle(x + swim, y, 5, SSD1306_WHITE);
    display.fillTriangle(x - 4 + swim, y, x - 11 + swim, y - 5 + tail, x - 11 + swim, y + 5 - tail, SSD1306_WHITE);
    display.fillRect(x + 2 + swim, y - 2, 2, 2, SSD1306_BLACK);
    display.drawCircle(x + 15, y + 6 - phase % 14, 1, SSD1306_WHITE);
  } else {
    printAt(x - 14 + phase % 2, y - 3, "BOOM!");
    for (int i = 0; i < 8; i++) {  // Sparks fly out of it.
      const float angle = i * PI / 4.0f + 0.4f;
      const int far = 7 + phase % 5;
      display.drawPixel(x + static_cast<int>(cosf(angle) * far * 2.0f), y + static_cast<int>(sinf(angle) * far), SSD1306_WHITE);
    }
  }
}

// NAP: a yawn, then sleeping under a blanket with a moon in the sky.
void drawNapScene(uint32_t now) {
  const uint32_t age = NAP_DURATION_MS - (nappingUntil - now);
  if (age < NAP_YAWN_MS) {
    drawStarbie(petX, PET_GROUND_Y, age < 200 ? NORMAL_FACE : YAWNING_FACE, false, now);
    return;
  }
  drawStarbie(petX, PET_GROUND_Y, SLEEPING_FACE, false, now);

  if (petStage() == 0) {  // Babies sleep with a pacifier.
    const int suck = (now / 350) % 2;
    display.fillCircle(petX + 16, PET_GROUND_Y + 26 + suck, 3, SSD1306_WHITE);
    display.drawPixel(petX + 16, PET_GROUND_Y + 26 + suck, SSD1306_BLACK);
  }
  const int breath = sinf(now / 700.0f) > 0.0f ? 1 : 0;
  const int hidden = max(0, 9 - static_cast<int>((age - NAP_YAWN_MS) / 50));
  const int top = PET_GROUND_Y + 24 - breath + hidden;
  const int wider = 16 * (swollenSize(now) - 100) / 100;
  display.fillRoundRect(petX - 2 - wider, top, 36 + wider * 2, 14, 3, SSD1306_WHITE);
  for (int dot = 0; dot < 6; dot++) {
    display.fillRect(petX + 2 + dot * 5, top + 3 + (dot % 2) * 2, 2, 2, SSD1306_BLACK);
  }
  const uint32_t sleeping = age - NAP_YAWN_MS;
  const bool dreaming = sleeping > 3000 && sleeping % DREAM_MS < DREAM_MS - 2500 && now >= sayUntil;
  if (!dreaming) {
    drawSleepZs(now, petX, PET_GROUND_Y);
  }

  if (now >= levelUpEndsAt) {
    const int moonX = petX > PET_FARTHEST_X / 2 ? 14 : SCREEN_WIDTH - 15;
    const int side = petX > PET_FARTHEST_X / 2 ? 1 : -1;
    display.fillCircle(moonX, 12, 7, SSD1306_WHITE);
    display.fillCircle(moonX + side * 4, 10, 6, SSD1306_BLACK);
    for (int star = 0; star < 3; star++) {
      if ((now / 600 + star) % 3 != 0) {  // The stars twinkle in turn.
        display.drawPixel(moonX + side * (14 + star * 9), 6 + (star * 7) % 12, SSD1306_WHITE);
      }
    }
  }
  if (dreaming) {
    drawDream(sleeping / DREAM_MS, now);
  }
}

// Draws Starbie, remembers its pixels, and puts back what was on that spot. Then it
// can be drawn turned or stretched.
uint32_t *takePicture(int face, bool walking, uint32_t now) {
  static uint32_t picture[PET_SPRITE_HEIGHT];
  const int left = 44;  // A few pixels wider, because a thermometer sticks out.
  const int width = 42;
  const int top = 16;
  uint64_t behind[PET_SPRITE_HEIGHT];
  for (int y = 0; y < PET_SPRITE_HEIGHT; y++) {
    behind[y] = 0;
    for (int x = 0; x < width; x++) {
      behind[y] |= static_cast<uint64_t>(display.getPixel(left + x, top + y)) << x;
    }
  }
  display.fillRect(left, top, width, PET_SPRITE_HEIGHT, SSD1306_BLACK);
  const int oldX = lastDrawnPetX;
  wearHat = false;  // The hat is not part of the picture.
  drawStarbie(48, top, face, walking, now);
  wearHat = true;
  lastDrawnPetX = oldX;
  for (int y = 0; y < PET_SPRITE_HEIGHT; y++) {
    picture[y] = 0;
    for (int x = 0; x < width; x++) {
      if (x >= 4 && x < 4 + PET_SPRITE_WIDTH && display.getPixel(left + x, top + y)) {
        picture[y] |= 1UL << (x - 4);
      }
      display.drawPixel(left + x, top + y, behind[y] >> x & 1 ? SSD1306_WHITE : SSD1306_BLACK);
    }
  }
  return picture;
}

// How big it is after too much food, in percent.
int swollenSize(uint32_t now) {
  if (stuffed == 0) {
    return 100;
  }
  int size = 105 + stuffed * 18;
  if (sceneStartedAt != 0 && scene == EAT_REACTION && eatenFood != MEDICINE) {
    const int before = stuffedBefore == 0 ? 100 : 105 + stuffedBefore * 18;
    const int eaten = constrain(static_cast<int>(now - sceneStartedAt) - COOKIE_DROP_MS, 0, COOKIE_BITES * COOKIE_BITE_MS);
    size = before + (size - before) * eaten / (COOKIE_BITES * COOKIE_BITE_MS);
  }
  return size + static_cast<int>(sinf(now / 200.0f) * 3.0f);
}

// Starbie after far too much food. "up" lifts it off the ground.
void drawSwollenStarbie(int x, int up, int wide, int high, int face, bool walking, uint32_t now) {
  const int hat = currentHat();
  plainHead = hat != 0;
  const uint32_t *const picture = takePicture(face, walking, now);
  plainHead = false;
  const int width = 32 * wide / 100;
  const int height = 32 * high / 100;
  const int left = constrain(x + 16 - width / 2, 0, max(0, SCREEN_WIDTH - width));
  const int top = SCREEN_HEIGHT - height - up;
  for (int row = 0; row < height; row++) {
    for (int column = 0; column < width; column++) {
      if (picture[row * 32 / height] >> (column * 32 / width) & 1) {
        display.drawPixel(left + column, top + row, SSD1306_WHITE);
      }
    }
  }
  if (hat) {  // The hat stays small, which looks even sillier.
    const int head = petStage() == 0 ? 12 : 9;
    drawHat(left + width / 2 - 16, top + head * height / 32 - head, hat, petStage() == 0);
  }
  if (currentView == PET_VIEW) {
    lastDrawnPetX = x;
  }
}

void drawTurnedStarbie(int centerX, int centerY, float angle, int face, uint32_t now) {
  const uint32_t *const picture = takePicture(face, true, now);
  display.clearDisplay();

  // Whole-number maths (1024 means 1.0) is much faster on this chip.
  const int cosine = static_cast<int>(cosf(angle) * 1024.0f);
  const int sine = static_cast<int>(sinf(angle) * 1024.0f);
  for (int y = -22; y <= 22; y++) {
    for (int x = -22; x <= 22; x++) {
      const int fromX = (x * cosine + y * sine + 16 * 1024 + 512) >> 10;
      const int fromY = (y * cosine - x * sine + 16 * 1024 + 512) >> 10;
      if (fromX >= 0 && fromX < 32 && fromY >= 0 && fromY < 32 &&
          (picture[fromY] >> fromX & 1)) {
        display.drawPixel(centerX + x, centerY + y, SSD1306_WHITE);
      }
    }
  }
}

void drawTumble(uint32_t now) {
  float x = tumbleX;
  float y = tumbleY;
  float angle = tumbleAngle;
  if (landingStartedAt != 0) {
    const float left = 1.0f - min(1.0f, static_cast<float>(now - landingStartedAt) / TUMBLE_LAND_MS);
    angle *= left;
    x = constrain(x, 16.0f, SCREEN_WIDTH - 16.0f);
    y = SCREEN_HEIGHT - 16 + (y - (SCREEN_HEIGHT - 16)) * left;
  }
  const int face = now - lastBonkAt < 250 ? DIZZY_FACE : OPEN_FACE;
  drawTurnedStarbie(static_cast<int>(x), static_cast<int>(y), angle, face, now);

  for (Spark &spark : sparks) {
    if (now < spark.endsAt) {
      spark.x += spark.speedX * frameMs / 1000.0f;
      spark.y += spark.speedY * frameMs / 1000.0f;
      display.fillRect(static_cast<int>(spark.x), static_cast<int>(spark.y), 2, 2, SSD1306_WHITE);
    }
  }
  drawBall(static_cast<int>(toyX), static_cast<int>(toyY));
  if (bonkCount > 0 && now - lastBonkAt < BONK_COMBO_MS) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE, SSD1306_BLACK);
    display.setCursor(2, 2);
    display.print("BONK x");
    display.print(bonkCount);
  }
}

void printAt(int x, int y, const char *text, int size) {
  display.setTextSize(size);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(x, y);
  display.print(text);
}

// BLAST: it swells up, bursts, and leaves some smoke and one level less.
void drawBlastScene(uint32_t age, uint32_t now) {
  if (age < BLAST_SWELL_MS) {
    const int size = 105 + 18 * MEALS_TO_BLAST + age * 45 / BLAST_SWELL_MS;
    const int shake = (now / 35) % 2 == 0 ? age / 500 : -static_cast<int>(age / 500);
    drawSwollenStarbie(petX + shake, 0, size, min(size, 180), (now / 120) % 2 == 0 ? OPEN_FACE : DIZZY_FACE, false, now);
    lastDrawnPetX = petX;
    return;
  }
  const int centerX = petX + 16;
  const int time = age - BLAST_SWELL_MS;
  if (time < 1700) {
    for (int chunk = 0; chunk < 26; chunk++) {  // Bits of cookie and star fly everywhere.
      const float angle = chunk * 2.4f;
      const float speed = 0.05f + (chunk * 7 % 11) * 0.011f;
      const int x = centerX + static_cast<int>(cosf(angle) * speed * time);
      const int y = 40 + static_cast<int>(sinf(angle) * speed * time - 0.03f * time + time * time / 26000.0f);
      const int size = 1 + chunk % 3;
      display.fillRect(x, y, size, size, SSD1306_WHITE);
    }
    display.drawCircle(centerX, 40, time / 9, SSD1306_WHITE);
    display.drawCircle(centerX, 40, time / 13, SSD1306_WHITE);
    if (time > 150) {
      display.fillRect(17, 17, 94, 26, SSD1306_BLACK);
      printAt(19 + (now / 50) % 2, 19, "BOOM!", 3);
    }
    if (time < 500 && (time / 120) % 2 == 0) {
      display.fillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_INVERSE);
    }
    return;
  }
  for (int puff = 0; puff < 4; puff++) {
    const int rise = (now / 40 + puff * 11) % 44;
    display.drawCircle(centerX - 9 + puff * 6, 58 - rise, 1 + rise / 9, SSD1306_WHITE);
  }
  display.fillRoundRect(centerX - 12, 60, 25, 4, 2, SSD1306_WHITE);  // ash
  char text[32];
  if (blastFromLevel > 1) {
    snprintf(text, sizeof(text), "LEVEL %d > %d", blastFromLevel, petLevel());
  } else {
    snprintf(text, sizeof(text), "OUCH!");
  }
  const int width = strlen(text) * 6;
  display.fillRect(63 - width / 2, 10, width + 2, 11, SSD1306_BLACK);
  printAt(64 - width / 2, 12, text);
}

// After a blast, only its ghost is left for a while.
void drawGhost(uint32_t now) {
  updateWalk(now);
  lastDrawnPetX = petX;
  const int x = petX + 16;
  const int y = 36 + static_cast<int>(sinf(now / 420.0f) * 4.0f);
  display.fillCircle(x, y - 4, 11, SSD1306_WHITE);
  display.fillRect(x - 11, y - 4, 23, 18, SSD1306_WHITE);
  for (int wave = 0; wave < 3; wave++) {  // The wavy edge of the sheet
    display.fillCircle(x - 8 + wave * 8 + (now / 300) % 2, y + 14, 3, SSD1306_BLACK);
  }
  display.drawFastHLine(x - 11, y + 15, 24, SSD1306_BLACK);
  display.fillRect(x - 5 + petFacing * 2, y - 7, 3, 5, SSD1306_BLACK);
  display.fillRect(x + 3 + petFacing * 2, y - 7, 3, 5, SSD1306_BLACK);
  display.fillCircle(x + petFacing * 2, y + 2, (now / 900) % 3 == 0 ? 2 : 1, SSD1306_BLACK);
  if (now >= sayUntil) {
    char text[16];
    snprintf(text, sizeof(text), "GHOST %d", static_cast<int>((ghostUntil - now) / 1000) + 1);
    printAt(2, 2, text);
  }
}

void drawPoops(int count, uint32_t now) {
  for (int i = 0; i < count; i++) {
    const int x = POOP_X[i];
    const int y = SCREEN_HEIGHT - 10;
    display.fillRoundRect(x - 1, y - 1, 14, 11, 3, SSD1306_BLACK);  // Keeps it apart from Starbie.
    display.fillRoundRect(x, y + 6, 12, 4, 1, SSD1306_WHITE);
    display.fillRoundRect(x + 2, y + 3, 8, 3, 1, SSD1306_WHITE);
    display.fillRect(x + 4, y, 3, 3, SSD1306_WHITE);
    display.drawPixel(x + 4, y + 7, SSD1306_BLACK);  // It looks back at you.
    display.drawPixel(x + 8, y + 7, SSD1306_BLACK);
    const int wiggle = (now / 250 + i) % 2;
    display.drawPixel(x + 1 + wiggle, y - 4, SSD1306_WHITE);
    display.drawPixel(x + 2 - wiggle, y - 6, SSD1306_WHITE);
    display.drawPixel(x + 10 - wiggle, y - 4, SSD1306_WHITE);
    display.drawPixel(x + 9 + wiggle, y - 6, SSD1306_WHITE);
  }
}

// CLEAN: a broom sweeps everything off the screen.
void drawCleanScene(uint32_t age, uint32_t now) {
  const int broom = static_cast<int>(age * 150 / CLEAN_DURATION_MS) - 12;
  drawStarbie(petX, PET_GROUND_Y - hopHeight((age % 450) / 450.0f, 6), HAPPY_FACE, false, now);
  drawPoops(cleaningPoops, now);
  display.fillRect(0, SCREEN_HEIGHT - 18, max(0, min(broom, petX - 1)), 18, SSD1306_BLACK);
  if (broom > petX + 32) {
    display.fillRect(petX + 33, SCREEN_HEIGHT - 18, broom - petX - 33, 18, SSD1306_BLACK);
  }
  display.fillRect(broom - 2, 26, 14, 38, SSD1306_BLACK);
  display.drawLine(broom + 9, 24, broom + 5, 52, SSD1306_WHITE);
  display.drawLine(broom + 10, 24, broom + 6, 52, SSD1306_WHITE);
  display.fillTriangle(broom + 5, 51, broom - 1, 63, broom + 11, 63, SSD1306_WHITE);
  for (int dust = 0; dust < 4; dust++) {
    display.drawPixel(broom + 14 + dust * 3, 62 - (now / 40 + dust * 5) % 9, SSD1306_WHITE);
  }
}

void drawUfo(int x, int y, uint32_t now) {
  display.fillCircle(x, y, 6, SSD1306_BLACK);
  display.drawCircle(x, y, 6, SSD1306_WHITE);  // glass dome
  display.fillRoundRect(x - 15, y + 1, 31, 7, 3, SSD1306_WHITE);
  for (int light = 0; light < 4; light++) {
    if ((now / 160 + light) % 2 == 0) {
      display.fillRect(x - 10 + light * 6, y + 4, 2, 2, SSD1306_BLACK);
    }
  }
}

// UFO: it borrows Starbie for a moment, and brings it back.
void drawUfoScene(uint32_t age, uint32_t now) {
  const int homeX = petX + 16;
  float away = 0.0f;  // How far off the screen the UFO is.
  float lift = 0.0f;  // 0 is on the ground, 1 is inside.
  if (age < 1300) {
    away = 1.0f - age / 1300.0f;
  } else if (age < 2800) {
    lift = (age - 1300) / 1500.0f;
  } else if (age < 4900) {
    lift = 1.0f;
    away = age < 3700 ? (age - 2800) / 900.0f : age < 4000 ? 1.0f : 1.0f - (age - 4000) / 900.0f;
  } else if (age < 6100) {
    lift = 1.0f - (age - 4900) / 1200.0f;
  } else {
    away = (age - 6100) / 1400.0f;
  }
  const int ufoX = homeX + static_cast<int>(away * away * (age < 1300 || age > 6100 ? -150.0f : 150.0f));
  const int ufoY = 8 + static_cast<int>(sinf(now / 250.0f) * 1.5f);
  if (lift < 1.0f) {
    const int up = static_cast<int>(lift * 40.0f);
    drawStarbie(petX, PET_GROUND_Y - up, age > 6100 ? DIZZY_FACE : lift > 0.0f ? OPEN_FACE : NORMAL_FACE, false, now);
    display.fillRect(petX, 0, 32, ufoY + 1, SSD1306_BLACK);
  }
  if (lift > 0.0f && lift < 1.0f) {
    display.drawLine(ufoX - 8, ufoY + 8, homeX - 22, SCREEN_HEIGHT - 1, SSD1306_WHITE);
    display.drawLine(ufoX + 8, ufoY + 8, homeX + 22, SCREEN_HEIGHT - 1, SSD1306_WHITE);
    for (int ray = 0; ray < 3; ray++) {
      const int y = SCREEN_HEIGHT - 1 - (now / 25 + ray * 16) % 46;
      const int half = 8 + (y - 16) * 14 / 48;
      display.drawPixel(homeX - half + 3, y, SSD1306_WHITE);
      display.drawPixel(homeX + half - 3, y, SSD1306_WHITE);
    }
  }
  drawUfo(ufoX, ufoY, now);
  lastDrawnPetX = petX;
}

// BUTTERFLY: Starbie follows it around, until it lands on its nose.
void drawButterflyScene(uint32_t age, uint32_t now) {
  const bool resting = age > 6200;
  const uint32_t flying = min(age, static_cast<uint32_t>(6200));
  const float reach = min(1.0f, flying / 1500.0f) * 44.0f;
  const int wanted = petX + static_cast<int>(sinf(flying / 850.0f) * reach);
  const int before = petX + static_cast<int>(sinf((flying - min(flying, static_cast<uint32_t>(40))) / 850.0f) * reach);
  const int x = constrain(wanted, 0, PET_FARTHEST_X);
  petFacing = wanted >= before ? 1 : -1;
  drawStarbie(x, PET_GROUND_Y - (resting ? 0 : hopHeight((flying % 700) / 700.0f, 5)),
              resting ? HAPPY_FACE : NORMAL_FACE, !resting, now);
  const int wingX = resting ? x + 16 : x + 16 + petFacing * 20;
  const int wingY = resting ? PET_GROUND_Y - 1 : 20 + static_cast<int>(sinf(age / 190.0f) * 8.0f);
  const int wing = (now / (resting ? 400 : 90)) % 2 == 0 ? 4 : 2;
  display.fillRect(wingX - 5, wingY - 5, 11, 8, SSD1306_BLACK);
  display.fillTriangle(wingX - 1, wingY, wingX - 1 - wing, wingY - 4, wingX - 1 - wing, wingY + 2, SSD1306_WHITE);
  display.fillTriangle(wingX + 1, wingY, wingX + 1 + wing, wingY - 4, wingX + 1 + wing, wingY + 2, SSD1306_WHITE);
  display.drawFastVLine(wingX, wingY - 3, 6, SSD1306_WHITE);
}

void drawGlass(int x, int y, int water) {
  display.drawLine(x, y, x + 2, y + 14, SSD1306_WHITE);
  display.drawLine(x + 11, y, x + 9, y + 14, SSD1306_WHITE);
  display.drawFastHLine(x + 2, y + 14, 8, SSD1306_WHITE);
  for (int row = 0; row < water; row++) {
    display.drawFastHLine(x + 2, y + 13 - row, 8, SSD1306_WHITE);
  }
}

// WATER: it asks you to drink something, and joins in when you do.
void drawThirsty(uint32_t now) {
  drawStarbie(20, PET_GROUND_Y - hopHeight((now % 900) / 450.0f, 5), OPEN_FACE, false, now);
  printAt(66, 4, "DRINK", 1);
  printAt(66, 14, "SOME WATER", 1);
  drawGlass(82, 34 + (now / 400) % 2, 9);
  printAt(66, 55, "THEN PRESS", 1);
}

void drawDrinkScene(uint32_t age, uint32_t now) {
  const bool done = age > 2200;
  drawStarbie(petX, PET_GROUND_Y - (done ? hopHeight((age - 2200) / 700.0f, 8) : 0),
              done ? HAPPY_FACE : (age / 200) % 2 == 0 ? OPEN_FACE : CHEWING_FACE, false, now);
  lastDrawnPetX = petX;
  drawGlass(petFacing > 0 ? petX + 34 : petX - 14, 47, max(0, 10 - static_cast<int>(age / 220)));
}

// GIFT: something nice comes down on a parachute.
void drawGiftScene(uint32_t age, uint32_t now) {
  const int x = petX + 16 + petFacing * 29;
  const int groundY = SCREEN_HEIGHT - 13;
  if (age < 3300) {
    const int y = age < 2300 ? -24 + static_cast<int>(age) * (groundY + 24) / 2300 : groundY;
    const int sway = age < 2300 ? static_cast<int>(sinf(age / 260.0f) * 3.0f) : 0;
    const int shake = age > 2600 ? (now / 50) % 2 : 0;
    if (age < 2300) {
      display.fillCircle(x + sway, y - 12, 9, SSD1306_WHITE);
      display.fillRect(x + sway - 9, y - 11, 19, 9, SSD1306_BLACK);
      display.drawLine(x + sway - 9, y - 11, x - 5 + sway, y, SSD1306_WHITE);
      display.drawLine(x + sway + 9, y - 11, x + 5 + sway, y, SSD1306_WHITE);
    }
    display.fillRect(x - 7 + sway + shake, y, 14, 13, SSD1306_WHITE);
    display.fillRect(x - 1 + sway + shake, y, 2, 13, SSD1306_BLACK);
    display.drawFastHLine(x - 7 + sway + shake, y + 5, 14, SSD1306_BLACK);
    drawStarbie(petX, PET_GROUND_Y, age < 2300 ? OPEN_FACE : NORMAL_FACE, false, now);
    return;
  }
  const int time = age - 3300;
  drawStarbie(petX, PET_GROUND_Y - hopHeight((time % 480) / 480.0f, 9), HAPPY_FACE, false, now);
  for (int spark = 0; spark < 10 && time < 1100; spark++) {
    const float angle = spark * PI / 5.0f;
    display.fillRect(x + static_cast<int>(cosf(angle) * time / 45.0f),
                     groundY + 4 + static_cast<int>(sinf(angle) * time / 45.0f), 2, 2, SSD1306_WHITE);
  }
  const int width = strlen(giftText) * 6;
  printAt(constrain(x - width / 2, 2, SCREEN_WIDTH - width - 2), max(4, groundY - 8 - time / 40), giftText);
}

void drawWalkingPet(uint32_t now) {
  const bool dizzy = now < dizzyUntil;
  const bool angry = !dizzy && now < angryUntil;
  const bool celebrating = now < levelUpEndsAt;
  int hop = 0;
  if (petHopStartedAt != 0) {
    const uint32_t hopAge = now - petHopStartedAt;
    hop = hopHeight(static_cast<float>(hopAge) / PET_HOP_MS, PET_HOP_HEIGHT);
    if (hopAge >= PET_HOP_MS) {
      petHopStartedAt = 0;
    }
  }
  const bool hopping = petHopStartedAt != 0;

  bool walking = false;
  int x = petX;
  if (dizzy) {  // Sway from side to side.
    x = constrain(petX + static_cast<int>(sinf(now / 130.0f) * 2.5f), 0, PET_FARTHEST_X);
    lastWalkAt = now;
  } else if (!hopping) {
    walking = updateWalk(now);
    x = petX;
  }

  int face = NORMAL_FACE;
  if (dizzy) {
    face = DIZZY_FACE;
  } else if (angry) {
    face = ANGRY_FACE;
    hop = max(hop, (now / 110) % 2 == 0 ? 0 : 2);  // Stomp, stomp, stomp.
  } else if (hopping || celebrating) {
    face = HAPPY_FACE;
  } else if (life.sick) {
    face = SICK_FACE;
  } else if (pet.fullness <= 25 || pet.energy <= 25 || pet.joy <= 25) {
    face = SAD_FACE;
  } else if (life.temper == GRUMPY_DAY) {
    face = ANGRY_FACE;
  } else if (life.temper == CHEERFUL_DAY) {
    face = HAPPY_FACE;
    hop = max(hop, hopHeight((now % 6000) / 400.0f, 7));
  } else if (isNight() && now % 14000 < 1500) {
    face = YAWNING_FACE;
  }
  if (stuffed > 0 && face != ANGRY_FACE && face != DIZZY_FACE) {
    face = OPEN_FACE;
  }
  // Everybody walks in their own way: babies toddle, and grown-ups glide.
  if (walking && petStage() == 0) {
    hop = max(hop, (now / 160) % 2 == 0 ? 2 : 0);
  }
  drawStarbie(x, PET_GROUND_Y - hop, face, walking, now);

  if (dizzy) {  // Little stars circle around its head.
    for (int star = 0; star < 3; star++) {
      const float turn = now / 250.0f + star * 2.1f;
      drawSparkle(x + 16 + static_cast<int>(cosf(turn) * 18.0f),
                  PET_GROUND_Y - 3 + static_cast<int>(sinf(turn) * 4.0f));
    }
  } else if (angry) {  // Steam puffs out on both sides.
    const int puff = (now / 60) % 10;
    const int size = 1 + puff / 4;
    display.drawCircle(x - 1 - puff / 2, PET_GROUND_Y + 8 - puff, size, SSD1306_WHITE);
    display.drawCircle(x + 32 + puff / 2, PET_GROUND_Y + 8 - puff, size, SSD1306_WHITE);
    if (now >= sayUntil) {
      printAt(2, 2, "HMPH!!");
    }
  } else if ((now / 250) % 2 == 0) {
    drawSparkle(x - 4, PET_GROUND_Y + 18);
  }
}

void drawSkyIcon(int x, int y, int sky) {
  if (sky == SKY_SUN && isNight()) {  // A clear night
    display.fillCircle(x + 4, y + 4, 4, SSD1306_WHITE);
    display.fillCircle(x + 6, y + 3, 3, SSD1306_BLACK);
    return;
  }
  if (sky == SKY_SUN) {
    display.fillCircle(x + 4, y + 4, 2, SSD1306_WHITE);
    display.drawPixel(x + 4, y, SSD1306_WHITE);
    display.drawPixel(x + 4, y + 8, SSD1306_WHITE);
    display.drawPixel(x, y + 4, SSD1306_WHITE);
    display.drawPixel(x + 8, y + 4, SSD1306_WHITE);
    display.drawPixel(x + 1, y + 1, SSD1306_WHITE);
    display.drawPixel(x + 7, y + 1, SSD1306_WHITE);
    display.drawPixel(x + 1, y + 7, SSD1306_WHITE);
    display.drawPixel(x + 7, y + 7, SSD1306_WHITE);
    return;
  }
  display.fillCircle(x + 3, y + 3, 2, SSD1306_WHITE);  // a cloud
  display.fillCircle(x + 6, y + 3, 1, SSD1306_WHITE);
  display.fillRect(x + 1, y + 3, 8, 3, SSD1306_WHITE);
  if (sky != SKY_CLOUD) {
    display.drawPixel(x + 2, y + 7, SSD1306_WHITE);
    display.drawPixel(x + 5, y + (sky == SKY_RAIN ? 7 : 8), SSD1306_WHITE);
    display.drawPixel(x + 8, y + 7, SSD1306_WHITE);
  }
}

// Real rain or snow outside also falls on the home screen.
void drawFallingWeather(uint32_t now) {
  if (outsideSky != SKY_RAIN && outsideSky != SKY_SNOW) {
    return;
  }
  for (int i = 0; i < 9; i++) {
    const int startX = (i * 53) % SCREEN_WIDTH;
    if (outsideSky == SKY_RAIN) {
      const int y = (now / 9 + i * 37) % (SCREEN_HEIGHT + 12) - 6;
      display.drawFastVLine(startX, y, 3, SSD1306_WHITE);
    } else {
      const int y = (now / 45 + i * 29) % (SCREEN_HEIGHT + 4);
      display.drawPixel(startX + static_cast<int>(sinf(now / 500.0f + i) * 3.0f), y, SSD1306_WHITE);
    }
  }
}

void drawClockAndWeather() {
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  struct tm parts;
  if (localClock(&parts)) {
    char text[8];
    snprintf(text, sizeof(text), "%02d:%02d", parts.tm_hour, parts.tm_min);
    if (!isNapping()) {  // The sky is for the dreams then.
      display.setCursor(97, 2);
      display.print(text);
    }
  }
  if (outsideSky != SKY_UNKNOWN && !isNapping()) {
    char text[8];
    snprintf(text, sizeof(text), "%d", static_cast<int>(outsideTemperature));
    const int width = strlen(text) * 6;
    display.setCursor(122 - width, 13);
    display.print(text);
    display.drawCircle(123, 14, 1, SSD1306_WHITE);  // the degree sign
    drawSkyIcon(110 - width, 12, outsideSky);
  }
}

// Stars that twinkle in turn, and a moon if there is room for it.
void drawNightSky(uint32_t now, bool withMoon) {
  if (withMoon) {
    display.fillCircle(9, 9, 6, SSD1306_WHITE);
    display.fillCircle(12, 7, 5, SSD1306_BLACK);
  }
  for (int star = 0; star < 6; star++) {
    if ((now / 700 + star) % 4 != 0) {
      display.drawPixel(26 + star * 11, 4 + (star * 13) % 17, SSD1306_WHITE);
    }
  }
}

// Two rockets take turns: they climb, and then burst into a ring of sparks.
void drawFireworks(uint32_t now) {
  for (int rocket = 0; rocket < 2; rocket++) {
    const uint32_t time = now + rocket * 1300;
    const int age = time % 2600;
    const int number = time / 2600 % 97;
    const int x = 14 + (number * 53 + rocket * 31) % 80;
    const int y = 9 + (number * 29) % 14;
    if (age < 500) {
      display.drawFastVLine(x, SCREEN_HEIGHT - (SCREEN_HEIGHT - y) * age / 500, 3, SSD1306_WHITE);
    } else if (age < 1300) {
      const float radius = 2.0f + (age - 500) / 80.0f;
      for (int spark = 0; spark < 10; spark++) {
        const float angle = spark * PI / 5.0f;
        display.drawPixel(x + static_cast<int>(cosf(angle) * radius),
                          y + static_cast<int>(sinf(angle) * radius) + (age - 500) / 250, SSD1306_WHITE);
      }
    }
  }
}

void drawSpeechBubble(const char *text) {
  const int width = strlen(text) * 6 + 7;
  const int x = constrain(lastDrawnPetX + 16 - width / 2, 0, max(0, SCREEN_WIDTH - width));
  const int tailX = constrain(lastDrawnPetX + 16, x + 4, x + width - 8);
  display.fillRoundRect(x, 0, width, 13, 4, SSD1306_BLACK);
  display.drawRoundRect(x, 0, width, 13, 4, SSD1306_WHITE);
  display.fillTriangle(tailX, 12, tailX + 4, 12, tailX, 17, SSD1306_WHITE);
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(x + 4, 3);
  display.print(text);
}

void drawPet() {
  display.clearDisplay();

  const uint32_t now = millis();
  const uint32_t sceneAge = now - sceneStartedAt;
  const bool inScene = sceneStartedAt != 0 && sceneAge < sceneDuration();
  if (tumbling) {
    drawTumble(now);
    return;
  }
  if (thirsty) {
    drawThirsty(now);
    return;
  }
  if (isNapping()) {
    drawNapScene(now);
  } else if (inScene && scene == EAT_REACTION) {
    drawEatScene(sceneAge, now);
  } else if (inScene && scene == CHASE_REACTION) {
    drawChaseScene(sceneAge, now);
  } else if (inScene && scene == BLAST_REACTION) {
    drawBlastScene(sceneAge, now);
  } else if (inScene && scene == CLEAN_REACTION) {
    drawCleanScene(sceneAge, now);
  } else if (inScene && scene == UFO_REACTION) {
    drawUfoScene(sceneAge, now);
  } else if (inScene && scene == BUTTERFLY_REACTION) {
    drawButterflyScene(sceneAge, now);
  } else if (inScene && scene == DRINK_REACTION) {
    drawDrinkScene(sceneAge, now);
  } else if (inScene && scene == GIFT_REACTION) {
    drawGiftScene(sceneAge, now);
  } else if (inScene) {
    drawPatScene(sceneAge, now);
  } else if (isGhost()) {
    drawGhost(now);
  } else {
    drawWalkingPet(now);
  }
  if (life.poops > 0 && (!inScene || scene == EAT_REACTION || scene == PAT_REACTION)) {
    drawPoops(life.poops, now);
  }
  const char *const greeting = todaysGreeting();
  if (!inScene) {
    if (greeting && !isNapping()) {
      drawFireworks(now);
    }
    drawFallingWeather(now);
    drawBall(static_cast<int>(toyX), static_cast<int>(toyY));
  }
  if (inScene) {
    return;  // Keep the sky clear for the cookie, the ball and the hand.
  }

  // Starbie tells you what it needs, in the same order as the mood light.
  const char *mood = nullptr;
  if (isGhost()) {
    if (now < sayUntil) {
      drawSpeechBubble(sayText);
    } else {
      drawClockAndWeather();
    }
    return;
  }
  if (life.sick) {
    mood = "sick...";
  } else if (pet.fullness <= 25) {
    mood = "hungry...";
  } else if (pet.energy <= 25) {
    mood = "sleepy...";
  } else if (pet.joy <= 25) {
    mood = "bored...";
  } else if (life.temper == GRUMPY_DAY) {
    mood = "grumpy";
  }
  if (now < levelUpEndsAt) {
    display.setTextSize(2);
    display.setTextColor(SSD1306_WHITE);
    const int level = petLevel();
    display.setCursor(level < 10 ? 16 : level < 100 ? 10 : 4, 2);
    display.print("LEVEL ");
    display.print(level);
    display.print("!");
    return;
  }
  if (now < sayUntil) {
    drawSpeechBubble(sayText);
    return;
  }
  if (greeting && !isNapping() && now % 40000 < 6000) {
    drawSpeechBubble(greeting);
    return;
  }
  if (mood != nullptr && !isNapping() && now >= angryUntil) {
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(2, 2);
    display.print(mood);
  }
  if (timerRunning && !isNapping()) {
    const int left = timerSecondsLeft();
    char text[12];
    snprintf(text, sizeof(text), "%d:%02d", left / 60, left % 60);
    display.setTextSize(1);
    display.setTextColor(SSD1306_WHITE);
    display.setCursor(2, 13);
    display.print(text);
  }
  if (isNight() && !isNapping()) {
    drawNightSky(now, mood == nullptr && !timerRunning && now >= angryUntil);
  }
  drawClockAndWeather();
}

// The alarm or the timer: Starbie jumps up and down, and the screen flashes.
void drawRinging() {
  const uint32_t now = millis();
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(2);
  display.setCursor(ringing == ALARM_RINGING ? 16 : 10, 1);
  display.print(ringing == ALARM_RINGING ? "WAKE UP!" : ringing == TIMER_RINGING ? "TIME'S UP" : "WELL DONE");
  const int hop = hopHeight((now % 420) / 420.0f, 10);
  drawStarbie(48, PET_GROUND_Y - hop, OPEN_FACE, false, now);
  display.setTextSize(1);
  display.setCursor(3, 40);
  display.print("PRESS");
  display.setCursor(3, 50);
  display.print("A KEY");
  drawHeart(100, 34 + hop / 2);
  drawHeart(114, 44 - hop / 2);
  if ((now / 500) % 2 == 0) {
    display.fillRect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, SSD1306_INVERSE);
  }
}

// FOCUS: Starbie reads a book with its glasses on, and watches you.
void drawFocus() {
  const uint32_t now = millis();
  const bool mad = now < focusMadUntil;
  display.clearDisplay();
  petFacing = 1;
  const bool turning = now % 7000 < 300;
  drawStarbie(6 + (mad ? (now / 50) % 2 : 0), PET_GROUND_Y - 1, mad ? ANGRY_FACE : NORMAL_FACE, false, now);
  if (!mad) {
    const bool baby = petStage() == 0;
    const int eyesX = 6 + 15 + (baby ? 1 : 2);
    const int eyesY = PET_GROUND_Y - 1 + (baby ? 21 : 18);
    const int apart = baby ? 4 : 5;
    display.drawRoundRect(eyesX - apart - 4, eyesY - 4, 9, 9, 3, SSD1306_WHITE);
    display.drawRoundRect(eyesX + apart - 4, eyesY - 4, 9, 9, 3, SSD1306_WHITE);
    display.fillRect(39, 51, 23, 12, SSD1306_BLACK);  // the book
    display.drawRoundRect(39, 52, 11, 10, 2, SSD1306_WHITE);
    display.drawRoundRect(50, 52, 11, 10, 2, SSD1306_WHITE);
    for (int line = 0; line < 3; line++) {
      display.drawFastHLine(42, 54 + line * 2, 6, SSD1306_WHITE);
      display.drawFastHLine(53, 54 + line * 2, 6, SSD1306_WHITE);
    }
    if (turning) {
      display.drawLine(50, 53, 54, 47, SSD1306_WHITE);
    }
  }
  const int left = focusSecondsLeft();
  char text[24];
  snprintf(text, sizeof(text), "%02d:%02d", left / 60, left % 60);
  printAt(left >= 6000 ? 54 : 60, 5, text, 2);
  display.drawRect(60, 25, 60, 5, SSD1306_WHITE);
  display.fillRect(61, 26, 58 - 58 * (left / 10) / max(1, static_cast<int>(focusLength / 10000)), 3, SSD1306_WHITE);
  if (mad) {
    printAt(54, 38, "PUT ME DOWN!");
    printAt(54, 49, "GO STUDY!");
  } else if ((now / 6000) % 3 == 0) {
    printAt(66, 38, "HOLD 2:");
    printAt(66, 48, "STOP");
  } else {
    printAt(66, 38, focusPickups == 0 ? "+15 XP" : "+10 XP");
  }
}

void drawUpdate() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(4, 4);
  display.print(updateMessage[0] ? updateMessage : "GETTING NEW CODE");
  display.drawRect(4, 18, 120, 9, SSD1306_WHITE);
  display.fillRect(6, 20, 116 * max(0, static_cast<int>(updatePercent)) / 100, 5, SSD1306_WHITE);
  drawStarbie(48, PET_GROUND_Y, HAPPY_FACE, true, millis());
  if (!updateMessage[0]) {
    display.setCursor(2, 44);
    display.print("KEEP ME");
    display.setCursor(84, 44);
    display.print("PLUGGED");
    display.setCursor(96, 54);
    display.print("IN");
  }
}

void drawMenuItem(int item) {
  const int boxWidth = 41;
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
  const char *label = MENU_ITEMS[item].label;
  if (funMenu) {
    const char *const fun[] = {"FOCUS", "STARS", "BADGES", "TOP 5"};
    label = fun[item];
  } else if (foodMenu) {
    label = FOODS[item == CAKE && life.sick ? static_cast<int>(MEDICINE) : item].label;
  } else if (item == 3 && life.poops > 0) {
    label = "CLEAN";
  }
  const int labelLength = strlen(label);
  display.setCursor(MENU_ITEM_X[item] - labelLength * 3, MENU_ITEM_Y[item] - 3);
  display.print(label);
  display.setTextColor(SSD1306_WHITE);
}

void drawMenu() {
  display.clearDisplay();
  // The two diagonal lines divide the screen into four big selection sectors.
  display.drawLine(0, 0, SCREEN_WIDTH - 1, SCREEN_HEIGHT - 1, SSD1306_WHITE);
  display.drawLine(0, SCREEN_HEIGHT - 1, SCREEN_WIDTH - 1, 0, SSD1306_WHITE);
  display.fillCircle(static_cast<int>(menuBallX), static_cast<int>(menuBallY), 4,
                     SSD1306_WHITE);
  for (int item = 0; item < MENU_ITEM_COUNT; item++) {
    drawMenuItem(item);
  }

  display.drawCircle(MENU_CENTER_X, MENU_CENTER_Y, 11, SSD1306_WHITE);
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
  display.drawRect(4, 26, 82, 8, SSD1306_WHITE);
  display.fillRect(5, 27, map(xp % XP_PER_LEVEL, 0, XP_PER_LEVEL, 0, 80), 6, SSD1306_WHITE);
  display.setCursor(4, 39);
  display.print("XP ");
  display.print(xp % XP_PER_LEVEL);
  display.print("/");
  display.print(XP_PER_LEVEL);
  display.setCursor(4, 53);
  display.print("BEST CATCH ");
  display.print(bestScore);
  const int facing = petFacing;
  petFacing = 1;
  drawStarbie(94, 20, HAPPY_FACE, false, millis());
  petFacing = facing;
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(94, 53);
  display.print("1:HAT");
}

void drawTopScores() {
  display.clearDisplay();
  display.setTextSize(1);
  display.fillRect(0, 0, SCREEN_WIDTH, 11, SSD1306_WHITE);
  display.setTextColor(SSD1306_BLACK);
  display.setCursor(25, 2);
  display.print("TOP VISITORS");
  display.setTextColor(SSD1306_WHITE);
  if (topScores[0].score == 0) {
    display.setCursor(13, 30);
    display.print("NOBODY PLAYED YET");
    return;
  }
  for (int i = 0; i < TOP_SCORE_COUNT && topScores[i].score > 0; i++) {
    display.setCursor(8, 14 + i * 10);
    display.print(i + 1);
    display.setCursor(26, 14 + i * 10);
    display.print(topScores[i].name);
    display.setCursor(98, 14 + i * 10);
    display.print(topScores[i].score);
  }
}

void drawBadges() {
  display.clearDisplay();
  int earned = 0;
  for (int i = 0; i < BADGE_COUNT; i++) {
    const int x = 8 + i * 16;
    const int y = 25;
    if (life.badges >> i & 1) {
      earned++;
      display.fillCircle(x, y, 5, SSD1306_WHITE);
      display.drawFastHLine(x - 2, y, 5, SSD1306_BLACK);
      display.drawFastVLine(x, y - 2, 5, SSD1306_BLACK);
    } else {
      display.drawCircle(x, y, 3, SSD1306_WHITE);
    }
    if (i == selectedBadge) {
      display.drawFastHLine(x - 5, y + 6, 11, SSD1306_WHITE);
    }
  }
  char text[24];
  snprintf(text, sizeof(text), "BADGES %d/%d", earned, BADGE_COUNT);
  printAt(4, 2, text);
  printAt(80, 2, "1: NEXT");
  printAt(4, 43, life.badges >> selectedBadge & 1 ? BADGES[selectedBadge].name : "???");
  printAt(4, 54, BADGES[selectedBadge].how);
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

void drawTeach() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(4, 2);
  display.print("MOVE FOR ");
  display.print(MENU_ITEMS[teachAction].label);
  for (int i = 0; i < MOVE_EXAMPLES; i++) {  // One dot for each example.
    const int x = 24 + i * 20;
    if (i < teachCount || (teachEndsAt != 0 && teachCount < 0)) {
      display.fillCircle(x, 20, 5, SSD1306_WHITE);
    } else {
      display.drawCircle(x, 20, 5, SSD1306_WHITE);
    }
  }
  if (teachEndsAt != 0) {
    display.setCursor(4, 34);
    display.print(teachMessage);
    if (teachCount < 0) {
      display.print(" ");
      display.print(MENU_ITEMS[-1 - teachCount].label);
    }
    display.setCursor(4, 46);
    if (strcmp(teachMessage, "GOT IT!") != 0) {
      display.print("TRY AGAIN");
    } else if (learningPercent >= 0) {
      display.print("LEARNING ");
      display.print(static_cast<int>(learningPercent));
      display.print("%");
    } else {
      display.print("NOW TRY IT");
    }
    return;
  }
  display.setCursor(4, 34);
  display.print(waitForQuiet ? "HOLD STILL..." : moving ? "WATCHING..." : "DO YOUR MOVE!");
  display.setCursor(4, 54);
  display.print("2: STOP");
}

void drawSettings() {
  display.clearDisplay();
  display.setTextSize(1);
  const char *const values[SETTING_COUNT] = {
    BRIGHTNESS_NAMES[settings.brightness],
    SLEEP_NAMES[settings.autoSleep],
    ON_OFF_NAMES[settings.needs],
    ON_OFF_NAMES[settings.moodLight],
    ON_OFF_NAMES[settings.phone],
    ON_OFF_NAMES[settings.online],
  };
  for (int row = 0; row < SETTING_COUNT; row++) {
    const int y = 1 + row * 9;
    if (row == selectedSetting) {
      display.fillRoundRect(0, y - 1, SCREEN_WIDTH, 9, 2, SSD1306_WHITE);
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
  display.setCursor(6, 56);
  display.print("HOLD 2: BACK");
}

void drawPairingCode() {
  display.clearDisplay();
  display.setTextColor(SSD1306_WHITE);
  display.setTextSize(1);
  display.setCursor(13, 6);
  display.print("TYPE THIS ON YOUR");
  display.setCursor(31, 17);
  display.print("PHONE OR PC");
  char code[8];
  snprintf(code, sizeof(code), "%06lu", static_cast<unsigned long>(pairingCode));
  display.setTextSize(3);
  display.setCursor(11, 35);
  display.print(code);
}

void drawCurrentView() {
  if (pairing) {
    drawPairingCode();
  } else if (ringing) {
    drawRinging();
  } else if (currentView == TOP_VIEW) {
    drawTopScores();
  } else if (currentView == FOCUS_VIEW) {
    drawFocus();
  } else if (currentView == BADGES_VIEW) {
    drawBadges();
  } else if (currentView == MENU_VIEW) {
    drawMenu();
  } else if (currentView == LEVEL_VIEW) {
    drawLevel();
  } else if (currentView == GAME_VIEW) {
    drawGame();
  } else if (currentView == SETTINGS_VIEW) {
    drawSettings();
  } else if (currentView == TEACH_VIEW) {
    drawTeach();
  } else if (currentView == STATS_VIEW) {
    drawStats();
  } else {
    drawPet();
  }
  display.display();
}

// After an update, the old version stays in memory until the new one has run well for
// a while. If the new one crashes before that, the old one comes back by itself.
extern "C" bool verifyRollbackLater() {
  return true;
}

void setup() {
  Serial.setTxBufferSize(2048);  // Room for a whole picture of the screen.
  Serial.begin(115200);
  Serial.setTxTimeoutMs(5);  // Never let a computer that isn't listening hold Starbie up.
  pinMode(LED_RED_PIN, OUTPUT);
  pinMode(LED_GREEN_PIN, OUTPUT);
  pinMode(LED_BLUE_PIN, OUTPUT);

  setRgbLed(0, 0, 0);  // Start with LED off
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
  display.setTextWrap(false);  // Text at the edge is cut off, not moved to the other side.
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

  loadNetSettings();
  netLock = xSemaphoreCreateMutex();
  phoneCommands = xQueueCreate(6, COMMAND_SIZE);
  makePetId();
  onlineCommands = xQueueCreate(4, sizeof(OnlineCommand));
  loadMoves();
  loadTopScores();
  updatePhoneRadio();
  WiFi.setHostname(BLE_NAME);  // The name that a router or phone hotspot shows.
  xTaskCreate(netTask, "net", 10240, nullptr, 1, nullptr);
  if (settings.moodLight) {
    ledTestAt = max(1UL, static_cast<unsigned long>(millis()));  // Show that all three colours work.
  }
}

// millis() starts again from 0 after 49 days. Forget every "until" time then, or
// they would all lie far in the future.
void forgetTimers() {
  const uint32_t now = millis();
  petHopStartedAt = nappingUntil = sceneStartedAt = landingStartedAt = 0;
  ghostUntil = poopAt = nextEventAt = focusMadUntil = 0;
  lastWaterAt = thirstySince = now;
  stuffedAt = lastLifeMinuteAt = now;
  lastRantAt = wokeUpAt = stillSince = firstPokeAt = firstShakeAt = now;
  touchedUntil = lastShakeAt = 0;
  dizzyUntil = angryUntil = levelUpEndsAt = sayUntil = toyFreeUntil = 0;
  teachEndsAt = teachEndsAt != 0 ? now + 1000 : 0;
  pauseStartsAt = now + 6000;
  pauseEndsAt = now + 8000;
  for (Spark &spark : sparks) {
    spark.endsAt = 0;
  }
}

void loop() {
  static uint32_t lastFrameAt = 0;
  const uint32_t frameStart = millis();
  if (frameStart < lastFrameAt) {
    forgetTimers();
  }
  frameMs = constrain(static_cast<float>(frameStart - lastFrameAt), 1.0f, 80.0f);
  lastFrameAt = frameStart;

  static bool provenGood = false;
  if (!provenGood && frameStart > 20000) {
    provenGood = true;
    esp_ota_mark_app_valid_cancel_rollback();
  }
  if (updatePercent >= 0) {  // Everything else waits until the update is done.
    if (screenAsleep) {
      wakeScreen();
    }
    drawUpdate();
    display.display();
    delay(20);
    return;
  }

  updateMpu();
  updateDht();
  updatePetTimers();
  updateLife();
  updateAlarms();
  handleButtons();
  updateRemote();
  updateNeeds();
  goHome();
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
  updateMoves();
  if (currentView == PET_VIEW && !ringing) {
    updateTumble();
    updateToy();
  } else {
    stopTumble();
  }

  drawCurrentView();
  delay(1);  // Sending the picture already takes about 25 ms.
}
