#include <Keyboard.h>

#ifndef LED_BUILTIN
#define LED_BUILTIN PC13            // Black Pill on-board LED (lit when the pin is LOW)
#endif

// ---------- Hardware ----------
const uint8_t  NUM_CHORD_BUTTONS = 5;
const uint32_t CHORD_PINS[NUM_CHORD_BUTTONS] = { PA1, PA2, PA3, PA4, PA5 };   // bit 0 .. bit 4
const uint32_t NUMBER_PIN = PA6;    // one-shot NUMBER button
const uint32_t SHIFT_PIN  = PA7;    // one-shot SHIFT button
const uint32_t SYMBOL_PIN = PB0;    // one-shot SYMBOL button (not PA8: that is a USB pin)

// Layout of the 8-bit button mask used below
const uint8_t CHORD_BITS = 0x1F;    // bits 0..4 : the five chord buttons
const uint8_t NUMBER_BIT = 1 << 5;  // bit 5     : NUMBER button
const uint8_t SHIFT_BIT  = 1 << 6;  // bit 6     : SHIFT button
const uint8_t SYMBOL_BIT = 1 << 7;  // bit 7     : SYMBOL button

// ---------- Timing (milliseconds) ----------
const uint32_t DEBOUNCE_MS = 15;    // a button pattern must stay unchanged this long to count
const uint32_t KEY_HOLD_MS = 20;    // how long the USB key stays "down"
const uint32_t KEY_GAP_MS  = 20;    // pause after the key-up, before the next chord is read

// ---------- Chord -> key tables ----------
// Index = chord value (0..31). A 0 in a table means "send nothing".

// Normal mode: lowercase letters
const uint8_t CHORD_MAP[32] = {
   0,  'a', 'b', 'c', 'd', 'e', 'f', 'g',    //  0 ..  7
  'h', 'i', 'j', 'k', 'l', 'm', 'n', 'o',    //  8 .. 15
  'p', 'q', 'r', 's', 't', 'u', 'v', 'w',    // 16 .. 23
  'x', 'y', 'z',  0,   ' ',   0,  '\b', '\r'      // 24 .. 31  (27..31 unused for now)
};

// The one chord after the NUMBER button: chords a..i give 1..9, chord j gives 0
const uint8_t NUMBER_MAP[32] = {
   0,  '1', '2', '3', '4', '5', '6', '7',    //  0 ..  7
  '8', '9', '0',  0,   0,   0,   0,   0,     //  8 .. 15
   0,   0,   0,   0,   0,   0,   0,   0,     // 16 .. 23
   0,   0,   0,   0,   0,   0,   0,   0      // 24 .. 31
};

// The one chord after the SYMBOL button
const uint8_t SYMBOL_MAP[32] = {
   0,  '!', '@', '#', '$', '%', '&', '*',    //  0 ..  7
  '(', ')', '-', '_', '=', '+', '[', ']',    //  8 .. 15
  '{', '}', ';', ':', '\'', '"', ',', '.',   // 16 .. 23
  '<', '>', '/', '?', '\\', '|', '`', '~'    // 24 .. 31
};
// (SHIFT mode needs no table: it capitalises the letter from CHORD_MAP.)

// ---------- Modes ----------
const uint8_t MODE_NORMAL = 0;      // lowercase letters (the default)
const uint8_t MODE_SHIFT  = 1;      // the next chord types a capital letter
const uint8_t MODE_NUMBER = 2;      // the next chord types a digit
const uint8_t MODE_SYMBOL = 3;      // the next chord types a symbol
uint8_t currentMode = MODE_NORMAL;

// ---------- State ----------
uint8_t  lastRaw    = 0;    // most recent raw reading of all 8 buttons
uint8_t  stableMask = 0;    // debounced reading
uint32_t lastChange = 0;    // when the raw reading last changed
uint8_t  chord      = 0;    // every chord button seen pressed since the first one went down

// Returns an 8-bit mask: bits 0..4 = chord buttons 1..5, bit 5 = NUMBER, bit 6 = SHIFT, bit 7 = SYMBOL.
uint8_t readButtons() {
  uint8_t mask = 0;
  for (uint8_t i = 0; i < NUM_CHORD_BUTTONS; i++) {
    if (digitalRead(CHORD_PINS[i]) == LOW) {    // pressed = LOW (pull-up + button to GND)
      mask |= (1 << i);
    }
  }
  if (digitalRead(NUMBER_PIN) == LOW) mask |= NUMBER_BIT;
  if (digitalRead(SHIFT_PIN)  == LOW) mask |= SHIFT_BIT;
  if (digitalRead(SYMBOL_PIN) == LOW) mask |= SYMBOL_BIT;
  return mask;
}

// Capital version of a lowercase letter; any other key is returned unchanged.
uint8_t capital(uint8_t key) {
  return (key >= 'a' && key <= 'z') ? (uint8_t)(key - 'a' + 'A') : key;
}

// Types the character assigned to a chord value in the current mode (if there is one).
void sendChord(uint8_t value) {
  uint8_t key = 0;
  if (value < 32) {
    if (currentMode == MODE_NUMBER)      key = NUMBER_MAP[value];
    else if (currentMode == MODE_SYMBOL) key = SYMBOL_MAP[value];
    else if (currentMode == MODE_SHIFT)  key = capital(CHORD_MAP[value]);
    else                                 key = CHORD_MAP[value];
  }

  currentMode = MODE_NORMAL;                    // one-shot: ANY chord ends SHIFT / NUMBER / SYMBOL mode
  if (key == 0) return;                         // unused chord: stay silent

  digitalWrite(LED_BUILTIN, LOW);               // LED on while typing
  Keyboard.press(key);                          // a capital letter or symbol also sends Shift when needed
  delay(KEY_HOLD_MS);
  Keyboard.release(key);
  delay(KEY_GAP_MS);
}

// LED shows the armed mode: off = normal, solid = SHIFT, fast blink = NUMBER, slow blink = SYMBOL.
void updateLed() {
  bool on = false;
  if (currentMode == MODE_SHIFT) {
    on = true;
  } else if (currentMode == MODE_NUMBER) {
    on = ((millis() / 150) % 2) == 0;           // fast blink
  } else if (currentMode == MODE_SYMBOL) {
    on = ((millis() / 500) % 2) == 0;           // slow blink
  }
  digitalWrite(LED_BUILTIN, on ? LOW : HIGH);   // the LED is active-low
}

void setup() {
  for (uint8_t i = 0; i < NUM_CHORD_BUTTONS; i++) {
    pinMode(CHORD_PINS[i], INPUT_PULLUP);
  }
  pinMode(NUMBER_PIN, INPUT_PULLUP);
  pinMode(SHIFT_PIN,  INPUT_PULLUP);
  pinMode(SYMBOL_PIN, INPUT_PULLUP);
  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, HIGH);              // LED off

  Keyboard.begin();                             // starts USB (the core may reconfigure some pins here)

  // Take the first reading AFTER USB has started. A button that is already down
  // (or a pin that reads low) at power-up counts as "held", not as a fresh press,
  // so it cannot arm SHIFT / NUMBER / SYMBOL on its own.
  delay(50);
  lastRaw    = readButtons();
  stableMask = lastRaw;
  lastChange = millis();
}

void loop() {
  uint8_t  raw = readButtons();
  uint32_t now = millis();

  if (raw != lastRaw) {                         // something changed: restart the debounce timer
    lastRaw    = raw;
    lastChange = now;
  }

  // Accept the pattern once it has been steady long enough.
  if (lastRaw != stableMask && (now - lastChange) >= DEBOUNCE_MS) {
    uint8_t previous = stableMask;
    stableMask = lastRaw;

    // 1) Chord buttons: collect them, and type the chord once all five are released.
    uint8_t chordNow = stableMask & CHORD_BITS;
    if (chordNow != 0) {
      chord |= chordNow;                        // still building the chord
    } else if (chord != 0) {
      sendChord(chord);                         // everything released: type it
      chord = 0;
    }

    // 2) Mode buttons: a fresh press arms that mode for the NEXT chord only.
    //    (Done after step 1, so a press that coincides with the end of a chord
    //    affects the following chord, not the one just typed.)
    uint8_t justPressed = stableMask & ~previous;
    if (justPressed & NUMBER_BIT) currentMode = MODE_NUMBER;
    if (justPressed & SHIFT_BIT)  currentMode = MODE_SHIFT;
    if (justPressed & SYMBOL_BIT) currentMode = MODE_SYMBOL;
  }

  updateLed();
}
