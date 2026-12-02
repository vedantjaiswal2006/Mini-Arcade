/*
  MINI ARCADE - Arduino Uno, I2C LCD 16x2, 2 buttons, 2 LEDs
  (same circuit as before, no changes)

  D2  Button 1   (NEXT)      D4  LED1
  D3  Button 2   (SELECT)    D5  LED2 (PWM pin, can fade)
  LCD I2C: SDA->A4, SCL->A5, address 0x27

  MENU:      NEXT = scroll, SELECT = open
  ANYWHERE:  hold BOTH buttons for about 1 second = back to the menu

  1. Simon Game  LEDs flash a pattern, repeat it. Button 1 = LED1, Button 2 = LED2.
                 Best score is saved even after power off.
  2. Reaction    wait for both LEDs to light, then press any button.
                 Best time is saved even after power off.
  3. LED Lab     NEXT = change pattern, SELECT = change speed.
  4. Stopwatch   SELECT = start/stop, NEXT = lap (running) or reset (stopped).
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <EEPROM.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

const uint8_t PIN_BTN1 = 2;
const uint8_t PIN_BTN2 = 3;
const uint8_t PIN_LED1 = 4;
const uint8_t PIN_LED2 = 5;

const int EE_SIMON = 0;   // 1 byte
const int EE_REACT = 2;   // 2 bytes

// ---------- debounced button ----------
struct Button {
  uint8_t pin;
  bool lastReading;
  bool stable;
  unsigned long lastChange;
};

Button btn1 = {PIN_BTN1, HIGH, HIGH, 0};
Button btn2 = {PIN_BTN2, HIGH, HIGH, 0};

// true once per press
bool pressed(Button &b) {
  bool r = digitalRead(b.pin);
  if (r != b.lastReading) {
    b.lastReading = r;
    b.lastChange = millis();
  }
  if (millis() - b.lastChange > 30 && r != b.stable) {
    b.stable = r;
    if (r == LOW) return true;
  }
  return false;
}

// ---------- helpers ----------
unsigned long ledOffAt = 0;   // when to switch the LEDs off again (0 = never)

void leds(bool a, bool b) {
  digitalWrite(PIN_LED1, a);
  digitalWrite(PIN_LED2, b);
}

void line(uint8_t row, String s) {
  while (s.length() < 16) s += ' ';
  lcd.setCursor(0, row);
  lcd.print(s.substring(0, 16));
}

String fmt(unsigned long t) {
  unsigned long tenths = t / 100;
  unsigned int m = (tenths / 600) % 100;
  unsigned int s = (tenths / 10) % 60;
  unsigned int d = tenths % 10;
  char b[12];
  snprintf(b, sizeof(b), "%02u:%02u.%u", m, s, d);
  return String(b);
}

// ---------- app list ----------
enum App : uint8_t { MENU, SIMON, REACT, LEDLAB, STOPW };
App app = MENU;
const char* const items[] = {"Simon Game", "Reaction", "LED Lab", "Stopwatch"};
const uint8_t NUM_ITEMS = 4;
uint8_t menuIdx = 0;

// ===================== SIMON =====================
enum SimonState : uint8_t { S_IDLE, S_SHOW, S_INPUT, S_OVER };
SimonState sState = S_IDLE;
uint8_t seq[32];
uint8_t sLen = 0, sPos = 0, sShowPos = 0, sScore = 0, sBest = 0;
bool sLedOn = false;
unsigned long sNext = 0;

void simonDraw() {
  switch (sState) {
    case S_IDLE:
      line(0, "Simon Game");
      line(1, "Best:" + String(sBest) + " push key");
      break;
    case S_SHOW:
      line(0, "Watch...");
      line(1, "Level " + String(sLen));
      break;
    case S_INPUT:
      line(0, "Your turn!");
      line(1, "Lv " + String(sLen) + " Best " + String(sBest));
      break;
    case S_OVER:
      line(0, "Game over!");
      line(1, "Score " + String(sScore) + " Best " + String(sBest));
      break;
  }
}

void simonStart() {
  sLen = 1;
  seq[0] = random(2);
  sShowPos = 0;
  sLedOn = false;
  sNext = millis() + 700;
  sState = S_SHOW;
  simonDraw();
}

void simonUpdate(bool p1, bool p2) {
  switch (sState) {
    case S_IDLE:
    case S_OVER:
      if (p1 || p2) simonStart();
      break;

    case S_SHOW:
      if (millis() >= sNext) {
        if (!sLedOn) {
          leds(seq[sShowPos] == 0, seq[sShowPos] == 1);
          sLedOn = true;
          sNext = millis() + max(150, 450 - sLen * 15);
        } else {
          leds(false, false);
          sLedOn = false;
          sShowPos++;
          if (sShowPos >= sLen) {
            sState = S_INPUT;
            sPos = 0;
            simonDraw();
          } else {
            sNext = millis() + 200;
          }
        }
      }
      break;

    case S_INPUT:
      if (p1 || p2) {
        uint8_t v = p1 ? 0 : 1;
        leds(v == 0, v == 1);
        ledOffAt = millis() + 150;
        if (v == seq[sPos]) {
          sPos++;
          if (sPos >= sLen) {                 // round finished
            if (sLen > sBest) {
              sBest = sLen;
              EEPROM.update(EE_SIMON, sBest);
            }
            if (sLen >= 32) {                 // maximum reached
              sScore = 32;
              sState = S_OVER;
            } else {
              seq[sLen] = random(2);
              sLen++;
              sShowPos = 0;
              sLedOn = false;
              sNext = millis() + 900;
              sState = S_SHOW;
            }
            simonDraw();
          }
        } else {                              // wrong button
          sScore = sLen - 1;
          sState = S_OVER;
          ledOffAt = 0;
          for (uint8_t i = 0; i < 3; i++) {
            leds(true, true);
            delay(120);
            leds(false, false);
            delay(120);
          }
          simonDraw();
        }
      }
      break;
  }
}

// ===================== REACTION =====================
enum ReactState : uint8_t { R_IDLE, R_WAIT, R_GO, R_RESULT };
ReactState rState = R_IDLE;
bool tooEarly = false;
unsigned long rTimer = 0, goTime = 0, rLast = 0;
unsigned int rBest = 0;

void reactDraw() {
  switch (rState) {
    case R_IDLE:
      line(0, "Reaction test");
      if (tooEarly) line(1, "Too early! retry");
      else if (rBest > 0) line(1, "Best " + String(rBest) + " ms");
      else line(1, "Press a button");
      break;
    case R_WAIT:
      line(0, "Get ready...");
      line(1, "wait for LEDs");
      break;
    case R_GO:
      line(0, "GO!!!");
      line(1, "");
      break;
    case R_RESULT:
      line(0, "Time: " + String(rLast) + " ms");
      line(1, "Best: " + String(rBest) + " ms");
      break;
  }
}

void reactUpdate(bool p1, bool p2) {
  bool p = p1 || p2;

  if (rState == R_WAIT && millis() >= rTimer) {
    rState = R_GO;
    goTime = millis();
    leds(true, true);
    reactDraw();
    return;
  }
  if (!p) return;

  switch (rState) {
    case R_IDLE:
    case R_RESULT:
      tooEarly = false;
      rState = R_WAIT;
      rTimer = millis() + random(2000, 5000);
      leds(false, false);
      reactDraw();
      break;
    case R_WAIT:
      rState = R_IDLE;
      tooEarly = true;
      reactDraw();
      break;
    case R_GO:
      rLast = millis() - goTime;
      leds(false, false);
      if (rBest == 0 || rLast < rBest) {
        rBest = (unsigned int)rLast;
        EEPROM.put(EE_REACT, rBest);
        leds(false, true);                    // LED2 flashes on a new record
        ledOffAt = millis() + 600;
      }
      rState = R_RESULT;
      reactDraw();
      break;
  }
}

// ===================== LED LAB =====================
const char* const modes[] = {"Blink", "Alternate", "Fade", "Heartbeat"};
const unsigned int periods[3] = {1600, 800, 400};
uint8_t lMode = 0, lSpeed = 1;

void labDraw() {
  line(0, "LED: " + String(modes[lMode]));
  line(1, "Speed " + String(lSpeed + 1) + "/3 N=mode");
}

void labUpdate(bool p1, bool p2) {
  if (p1) { lMode = (lMode + 1) % 4; labDraw(); }
  if (p2) { lSpeed = (lSpeed + 1) % 3; labDraw(); }

  unsigned int period = periods[lSpeed];
  unsigned long t = millis() % period;

  switch (lMode) {
    case 0:                                   // both blink together
      leds(t < period / 2, t < period / 2);
      break;
    case 1:                                   // take turns
      leds(t < period / 2, t >= period / 2);
      break;
    case 2: {                                 // LED2 fades, LED1 follows
      unsigned int ph = (unsigned long)t * 510 / period;
      uint8_t v = (ph < 255) ? ph : 510 - ph;
      analogWrite(PIN_LED2, v);
      digitalWrite(PIN_LED1, v > 127);
      break;
    }
    case 3: {                                 // double beat
      bool on = (t < period / 8) || (t >= period / 4 && t < period * 3 / 8);
      leds(on, on);
      break;
    }
  }
}

// ===================== STOPWATCH =====================
bool swRun = false;
unsigned long swStart = 0, swElapsed = 0, swLap = 0, swLastDraw = 0;

void swDraw() {
  unsigned long t = swRun ? millis() - swStart : swElapsed;
  line(0, fmt(t) + (swRun ? " run" : " stop"));
  if (swLap > 0) line(1, "Lap " + fmt(swLap));
  else line(1, swRun ? "NEXT=lap" : "SEL=go NEXT=rst");
}

void swUpdate(bool p1, bool p2) {
  if (p2) {
    if (swRun) {
      swElapsed = millis() - swStart;
      swRun = false;
    } else {
      swStart = millis() - swElapsed;
      swRun = true;
    }
    swDraw();
  }
  if (p1) {
    if (swRun) {
      swLap = millis() - swStart;
      digitalWrite(PIN_LED2, HIGH);
      ledOffAt = millis() + 150;
    } else {
      swElapsed = 0;
      swLap = 0;
    }
    swDraw();
  }
  digitalWrite(PIN_LED1, swRun);
  if (swRun && millis() - swLastDraw >= 100) {
    swLastDraw = millis();
    swDraw();
  }
}

// ===================== MENU / MAIN =====================
void menuDraw() {
  line(0, "MINI ARCADE  " + String(menuIdx + 1) + "/" + String(NUM_ITEMS));
  line(1, "> " + String(items[menuIdx]));
}

void openApp(uint8_t idx) {
  app = (App)(idx + 1);
  ledOffAt = 0;
  leds(false, false);
  switch (app) {
    case SIMON:  sState = S_IDLE; simonDraw(); break;
    case REACT:  rState = R_IDLE; tooEarly = false; reactDraw(); break;
    case LEDLAB: labDraw(); break;
    case STOPW:  swRun = false; swElapsed = 0; swLap = 0; swDraw(); break;
    default: break;
  }
}

void goMenu() {
  ledOffAt = 0;
  leds(false, false);
  app = MENU;
  menuDraw();
}

void setup() {
  pinMode(PIN_BTN1, INPUT_PULLUP);
  pinMode(PIN_BTN2, INPUT_PULLUP);
  pinMode(PIN_LED1, OUTPUT);
  pinMode(PIN_LED2, OUTPUT);
  randomSeed(analogRead(A0));

  sBest = EEPROM.read(EE_SIMON);
  if (sBest == 255) sBest = 0;                // empty EEPROM
  EEPROM.get(EE_REACT, rBest);
  if (rBest == 0xFFFF) rBest = 0;

  lcd.init();
  lcd.backlight();
  line(0, "MINI ARCADE");
  line(1, "2 buttons 2 LEDs");
  delay(1500);
  menuDraw();
}

void loop() {
  static unsigned long bothSince = 0;
  static bool exitFired = false;

  bool p1 = pressed(btn1);
  bool p2 = pressed(btn2);

  // hold both buttons -> back to menu
  if (btn1.stable == LOW && btn2.stable == LOW) {
    if (bothSince == 0) bothSince = millis();
    if (!exitFired && app != MENU && millis() - bothSince >= 800) {
      exitFired = true;
      goMenu();
      return;
    }
  } else {
    bothSince = 0;
    exitFired = false;
  }

  if (ledOffAt && millis() >= ledOffAt) {
    leds(false, false);
    ledOffAt = 0;
  }

  switch (app) {
    case MENU:
      if (p2) openApp(menuIdx);
      else if (p1) {
        menuIdx = (menuIdx + 1) % NUM_ITEMS;
        menuDraw();
      }
      break;
    case SIMON:  simonUpdate(p1, p2); break;
    case REACT:  reactUpdate(p1, p2); break;
    case LEDLAB: labUpdate(p1, p2);   break;
    case STOPW:  swUpdate(p1, p2);    break;
  }
}
