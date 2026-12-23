 //***********************************************************************************************************************************************
//**                                                         RAZMASYNTH TELEWIZOR FR4 - SPIKE RITUALS
//**                                                     (c) Benoit Bender & Kévin Tkac 2016/2026
//**                                                    
//**
//***********************************************************************************************************************************************

/*INFO:
 
 
 -Ressource de la librairie: https://code.google.com/p/arduino-tvout/
 
 Cablage de l'arduino Uno:
 -Sortie Sync sur Digital 9 + resistance de 1K (Sur les petits écran de Telewizor c'est 750r)
 -Sortie Video sur Digital 7 + Resistance 470r (Chez moi c'est 330r) Les deux sorties sont sommés par ces resistances pour former le signal composite.
 -Sortie audio de la librairie TVout sur digital 11, pas utilisé.
 -Boutton de Menu sur port 4
 -Boutton FX sur port 3
 -Boutton de Trig IN sur port 6
 */

#include <TVout.h>
#include <EEPROM.h>
#include <stdint.h>
#include "LOGORAZ.h"
#include "LOGOVECTOR.h"

// SPIKE 2026-12-21: RITUALS StP. Built from the Geometries module's base; the patterns are in rituals.h, the 72 sigils in sigils.h.

const uint8_t samplePin = 3;   // FX button
const uint8_t menuPin = 4;     // MENU button
const uint8_t trigIn = 6;      // TRIG IN      (CV IN = analog pin 0)
// SPIKE: button wiring. The FR4 reads a pressed button as HIGH (resistor on the board); the 26' as LOW. 0 = 26'-style buttons.
#define FR4_BUTTONS 1
#if FR4_BUTTONS
#define BTN_DOWN HIGH
#define BTN_MODE INPUT
#else
#define BTN_DOWN LOW
#define BTN_MODE INPUT_PULLUP
#endif

// all three are on port D: read straight from it (pinMode and digitalRead take 250 bytes more)
#define isHigh(pin) ((PIND >> (pin)) & 1)

uint8_t variable_couleur = 0;  // the pattern
uint8_t memoireBoutonCouleur = 0, fm_BoutonCouleur = 0;
volatile uint8_t numFrames = 0;   // countdown (61 Hz) for the pattern number shown after a MENU press
TVout TV;

#include "rituals.h"

ISR(TIMER0_COMPA_vect) { if (numFrames) numFrames--; }

void setup()
{
  cli();                                    // timer 0: 61 Hz
  TCCR0A = 0; TCCR0B = 0; TCNT0 = 0; OCR0A = 255;
  TCCR0A |= (1 << WGM01); TCCR0B |= (1 << CS12) | (1 << CS10); TIMSK0 |= (1 << OCIE0A);
  DDRD &= ~(1 << samplePin | 1 << menuPin | 1 << trigIn);        // inputs
  if (BTN_MODE == INPUT_PULLUP) PORTD |= 1 << samplePin | 1 << menuPin; else PORTD &= ~(1 << samplePin | 1 << menuPin);
  PORTD &= ~(1 << trigIn);
  TV.begin(NTSC, 120, 96);
  intro();
  variable_couleur = EEPROM.read(0);        // starts on the pattern it was on
  if (variable_couleur > MENU_LAST || isHigh(menuPin) == BTN_DOWN) variable_couleur = 0;  // MENU held at power-up = pattern 0
  numFrames = 75;
  sei();
}

uint8_t shownPattern = 255, fxInverted = 0, lastFr = 0, evLast = HIGH;
uint16_t evIdle = 0;

void loop()
{
  BoutonPoussoir();
  fresh = shownPattern != variable_couleur;
  if (fresh) { shownPattern = variable_couleur; memset(&st, 0, sizeof st); fxInverted = 0; evIdle = 0; TV.clear_screen(); }
  else if (isHigh(samplePin) == BTN_DOWN) { if (!fxInverted) { TV.delay_frame(1); TV.invert(); fxInverted = 1; } TV.delay_frame(1); return; }   // FX held: inverted and paused
  else if (fxInverted) { TV.delay_frame(1); TV.invert(); fxInverted = 0; }
  if ((uint8_t)display.frames == lastFr) TV.delay_frame(1);     // never more than one picture for each video frame
  el = (uint8_t)display.frames - lastFr; lastFr += el;           // everything moves by time, so a slow picture doesn't slow it down
  if (el > 6) el = 6;
  const uint8_t v = readCV(); cv = v < 26 ? 0 : v > 54 ? 28 : v - 26;

  Item it; memcpy_P(&it, &menu[variable_couleur], sizeof it);
  const uint8_t t = isHigh(trigIn); ev = t == HIGH && evLast == LOW; evLast = t;
  evIdle += el;
  if (ev) evIdle = 0; else if (evIdle >= 120 + it.every * 20) { evIdle = 120; ev = true; }   // nothing in trig: events by itself
  bt = UPDATE; skipDraw = false; it.f();
  if (!skipDraw) { render(it.f, 0); return; }
  redo = false;                                                  // the menu number on a direct pattern; when its time is up, off again
  if (numFrames) { patternNumber(); numShown = true; }
  else if (numShown) { for (uint8_t y = 0; y < 7; y++) run(y, 0, 9, 0); numShown = false; redo = true; }
}

// the CV as Brett1 read it on the 26': 0..63 (the average of 102 quick readings)
uint8_t readCV()
{
  ADCSRA = 0x82; ADMUX = 0x40; ADCSRA |= (1 << ADSC);
  while (!(ADCSRA & 0x10));
  ADCSRA |= (1 << ADSC);
  uint16_t sum = 0;
  for (uint8_t i = 102; i; i--) { while (!(ADCSRA & 0x10)); uint16_t v = ADCL; v |= ADCH << 8; ADCSRA |= (1 << ADSC); sum += v >> 2; }
  ADCSRA = 0;
  return sum / 408;
}

// the pattern number: a tiny 3x5 font, 15 bits a digit, rows top to bottom (bit 2 of each 3 = left pixel)
const uint16_t font3x5[10] PROGMEM = { 0x7B6F, 0x2C97, 0x73E7, 0x72CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF };
void digit(uint8_t x, uint8_t d)
{
  const uint16_t bits = pgm_read_word(&font3x5[d]);
  for (uint8_t i = 0; i < 15; i++) if (bits & (0x4000 >> i)) run(1 + i / 3, x + i % 3, x + i % 3, 1);
}
void patternNumber()
{
  if (!numFrames) return;
  for (uint8_t y = 0; y < 7; y++) run(y, 0, 9, 0);              // a black box behind it
  if (variable_couleur >= 10) digit(1, variable_couleur / 10);
  digit(5, variable_couleur % 10);
}

// ---------- the title (T1): RITUALS StP; the ringed chaos star draws itself, turns, and blows apart into FR-4 ----------
const uint8_t font5x7[9][7] PROGMEM = {      // each letter 7 rows, top first, 5 bits a row
  {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11},   // R
  {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E},   // I
  {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04},   // T
  {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E},   // U
  {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11},   // A
  {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F},   // L
  {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E},   // S
  {0x04, 0x04, 0x0E, 0x04, 0x04, 0x04, 0x03},   // t
  {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10},   // P
};
const uint8_t titleLine[11] PROGMEM = { 0, 1, 2, 3, 4, 5, 6, 255, 6, 7, 8 };
uint8_t titleT;
void titleStar()
{
  const uint8_t n = titleT / 7 + 1, out = st.star.out;
  if (titleT > 56 && !out) ring(60, 71, 23, 24 - min((titleT - 50) / 7, 3), 1);          // the ring closes round it, thicker and thicker
  for (uint8_t i = 0; i < n && i < 8; i++) arrow(st.star.p[i]);
  if (!out) ring(60, 71, 3, 0, 0);
}
void logo(const uint8_t *b, uint8_t x, int8_t y)                 // a picture: width, height, then its rows (TV.bitmap takes 570 bytes)
{
  const uint8_t w = pgm_read_byte(b), h = pgm_read_byte(b + 1); b += 2;
  for (uint8_t j = 0; j < h; j++, y++)
  {
    run(y, x, x + w - 1, 0);
    for (uint8_t i = 0; i < w; b++) for (uint8_t m = 0x80; m; m >>= 1, i++) if (pgm_read_byte(b) & m) run(y, x + i, x + i, 1);
  }
}
void intro()
{
  direct();
  for (int8_t y = -6; y < 35; y++) { TV.delay_frame(5); logo(LOGORAZ, 12, y); }   // the logo comes down
  for (uint8_t k = 0; k < 11; k++)
  {
    const uint8_t g = pgm_read_byte(&titleLine[k]);
    if (g != 255) for (uint8_t r = 0; r < 7; r++) { const uint8_t bits = pgm_read_byte(&font5x7[g][r]); for (uint8_t c = 0; c < 5; c++) if (bits & (0x10 >> c)) run(12 + r, 27 + k * 6 + c, 27 + k * 6 + c, 1); }
  }
  for (uint8_t x = 1; x <= 40; x++) { run(25, 60 - x, 59 + x, 1); if (!(x & 1)) TV.delay_frame(1); }   // a ruled line drawn out from the middle
  for (titleT = 0; titleT < 164; titleT++) { TV.delay_frame(1); const uint16_t w = titleT > 90 ? titleT - 90 : 0;
    starShape(1, w * w, 64, titleT > 150 ? (titleT - 150) * 4 : 0);
    for (uint8_t i = 0; i < 8; i++) for (uint8_t j = 1; j < 14; j += 2) st.star.p[i][j] += 23;   // 23 rows down
    render(titleStar, 48);
  }
  memset(display.screen + 48 * 15, 0, 48 * 15);
  direct(); logo(LOGOVECTOR, 7, 64);
  TV.delay_frame(200);
  TV.clear_screen();
}

void BoutonPoussoir()
{
  const uint8_t lectureBPcouleur = isHigh(menuPin);

  // INPUT_PULLUP :
  // LOW = bouton appuyé
  // HIGH = bouton relâché

  if ((memoireBoutonCouleur == LOW) && (lectureBPcouleur == BTN_DOWN))
  {
    // Premier passage pendant l’appui.
    memoireBoutonCouleur = HIGH;
    fm_BoutonCouleur = HIGH;
  }
  else if (lectureBPcouleur != BTN_DOWN)
  {
    // Bouton relâché : réarmement.
    memoireBoutonCouleur = LOW;
    fm_BoutonCouleur = LOW;
  }
  else if (memoireBoutonCouleur == HIGH)
  {
    // Bouton toujours maintenu : pas de nouvel incrément.
    fm_BoutonCouleur = LOW;
  }

  if (fm_BoutonCouleur == HIGH)
  {
    variable_couleur++;

    if (variable_couleur > MENU_LAST) // SPIKE: the last pattern's number
    {
      variable_couleur = 0;
    }

    numFrames = 75; // SPIKE: show the pattern number for about 1.2 s

    if (EEPROM.read(0) != variable_couleur)
    {
      EEPROM.write(0, variable_couleur);
    }
  }
}
