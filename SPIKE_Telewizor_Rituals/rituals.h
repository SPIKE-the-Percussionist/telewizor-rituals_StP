//************************************************************************************************************************************************
//**
//**                    SPIKE 2026-12-21: RITUALS StP - THE PATTERNS      (mock-ups/occult_module.html)
//**
//**  Every pattern: CV 26..54 (SPIKE's LFO range) = the whole range, 0..28 in the variable cv. Trig = an event (ev, a rising edge); with
//**  nothing in trig, each one makes its own events. FX held = the picture inverted and paused.
//**
//**  TVout's picture takes 3/4 of the Nano's time (about 64000 cycles are left in each video frame), so there are two ways to draw:
//**  STRIPS (solid shapes): the pattern works out its corners once (bt == UPDATE), then is called 8 times to draw. Each strip of 12 rows is made
//**    in a small buffer (band) and copied to the screen when it is finished, so nothing ever flickers.
//**  DIRECT (line drawings): the pattern calls direct() and draws on the screen itself, each line off where it was and on where it is now.
//**  run(), poly() and thick() never leave the strip or the screen; line() needs both ends on the screen (x 0..119, y 0..95).
//**
//************************************************************************************************************************************************
#ifndef RITUALS_H
#define RITUALS_H
#include "sigils.h"
#define PATTERN __attribute__((noinline)) void
#define BAND 12
#define UPDATE 255

uint8_t band[BAND * 15];
uint8_t *buf = band; uint8_t bt, bh = BAND;                      // where drawing lands: the buffer, its first row on the screen (or UPDATE), its rows
uint8_t xlo = 0, xhi = 119;                                      // run() stays between these columns
uint8_t el, cv; boolean ev, fresh, skipDraw, redo;               // video frames since the last picture, CV 0..28, trig event, first picture, no strips, repaint
const int8_t *tear = 0;                                          // 96 sideways shifts, one for each row (Your sigils)
boolean numShown = false;                                        // the pattern number is on the screen
uint8_t pen = 1;                                                 // thick()'s width

// each pattern's memory: only one runs at a time, so they all share this (cleared to 0 when a pattern starts)
union State {
  struct { uint16_t a, b, t; uint8_t k, r; } circle;
  struct { uint16_t p; uint8_t on, done, hold, mir; int8_t s[84]; } scribe;
  struct { uint16_t a, p[6]; } zodiac;
  struct { uint16_t a, u; int16_t e; uint8_t to; int8_t p[30][4]; } snake;
  struct { uint16_t a; int16_t b, g; uint8_t out; int8_t p[8][14]; } star;
  struct { uint16_t a, b; uint8_t neg, k, front; int8_t p[8][14]; } sphere;
  struct { uint16_t p, a; } monad;
  struct { uint16_t p, e; uint8_t hold, right; } moon;
  struct { uint16_t a; uint8_t j; } seal;
  struct { uint16_t p, w; uint8_t k; int8_t t[96]; } sigils;
  struct { uint16_t a[3], q[3]; int16_t o; uint8_t h; int8_t p[3][10][2]; } wheels;
  struct { uint16_t a; int16_t y, v; uint8_t w, r; } blade;
  struct { uint16_t t, t2, q; uint8_t b, r[72]; } sun;
  struct { uint16_t q[7]; uint8_t h; } maze;
} st;

// ---------- small maths ----------
uint16_t rnd16State = 0xBEEF;
uint8_t rnd8() { rnd16State ^= rnd16State << 7; rnd16State ^= rnd16State >> 9; rnd16State ^= rnd16State << 8; return (uint8_t)rnd16State; }
uint8_t rndN(uint8_t n) { return (uint16_t)rnd8() * n >> 8; }

const int8_t sin64[17] PROGMEM = { 0, 12, 25, 37, 49, 60, 71, 81, 90, 98, 106, 112, 117, 122, 125, 126, 127 };   // a quarter turn
int8_t sinT(uint8_t i) { i &= 63; const uint8_t j = i & 31; const int8_t v = pgm_read_byte(&sin64[j > 16 ? 32 - j : j]); return i & 32 ? -v : v; }
int16_t sinP(uint16_t ph)                                        // 16384 = a whole turn; -127..127
{
  ph &= 16383;
  const uint8_t i = ph >> 8; const int8_t a = sinT(i), d = sinT(i + 1) - a;
  return a + ((d * (int16_t)(ph & 255)) >> 8);
}
int16_t cosP(uint16_t ph) { return sinP(ph + 4096); }
int16_t wide(int16_t v) { return v + (v >> 3) + (v >> 5); }      // x 1.15: the TV's pixels are taller than wide
uint8_t root(uint8_t r, uint8_t d)                               // half the width of a circle of radius r, d rows from its middle
{
  const uint16_t q = r * r + r - d * d; uint8_t w = 0;
  for (uint8_t b = 64; b; b >>= 1) { const uint8_t t = w + b; if ((uint16_t)(t * t) <= q) w = t; }
  return w;
}
// the point r out and w across from (60, cy), turned by the angle whose cos and sin are c and s
void pt(int16_t *o, uint8_t cy, int16_t c, int16_t s, int16_t r, int16_t w)
{
  o[0] = 60 + ((wide(c * r - s * w) + 64) >> 7); o[1] = cy + ((s * r + c * w + 64) >> 7);
}
void pol(int16_t *o, int16_t r, uint16_t q) { pt(o, 48, cosP(q), sinP(q), r, 0); }


// ---------- where to draw ----------
void window(uint8_t top, uint8_t rows, uint8_t *b) { bt = top; bh = rows; buf = b; }
void direct() { skipDraw = true; window(0, 96, display.screen); }
boolean near(int16_t y, uint8_t h) { return y + h >= bt && y - h < bt + bh; }     // does anything within h rows of y land?

// ---------- drawing ----------
void run(int16_t y, int16_t a, int16_t b, uint8_t c)             // row y, from a to b
{
  y -= bt; if ((uint16_t)y >= bh) return;
  if (tear) { const int8_t o = tear[(uint8_t)y]; a += o; b += o; }
  if (a < xlo) a = xlo;
  if (b > xhi) b = xhi;
  if (a > b) return;
  uint8_t *p = buf + (uint8_t)y * 15 + ((uint8_t)a >> 3);
  uint8_t n = ((uint8_t)b >> 3) - ((uint8_t)a >> 3), m = 0xFF >> (a & 7); const uint8_t e = 0xFF << (7 - (b & 7));
  for (;;) { if (!n) m &= e; if (c) *p |= m; else *p &= ~m; if (!n--) return; p++; m = 0xFF; }
}
// a thin line; only its steps from..to-1 (0 = the first pixel)
void line(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t c, uint8_t from = 0, uint8_t to = 255)
{
  uint8_t dx, dy; boolean left = false; int8_t sy = 15, sr = 1;
#ifdef DESKTOP_TEST
  if (x0 > 119 || x1 > 119 || y0 > 95 || y1 > 95) offScreen(x0, y0, x1, y1);
#endif
  uint8_t r = y0 - bt, q = y1 - bt;                              // rows within the strip
  if (y1 >= y0) { if (y1 < bt || (y0 >= bt && r >= bh)) return; dy = y1 - y0; }
  else { if (y0 < bt || (y1 >= bt && q >= bh)) return; dy = y0 - y1; sy = -15; sr = -1; }
  if (x1 >= x0) dx = x1 - x0; else { dx = x0 - x1; left = true; }
  uint8_t *p = buf + ((int16_t)y0 - bt) * 15 + (x0 >> 3); uint8_t m = 0x80 >> (x0 & 7);
  const boolean flat = dx >= dy; const uint8_t a = flat ? dx : dy, b = flat ? dy : dx; int8_t e = a >> 1;
  for (uint8_t i = 0; i <= a; i++)
  {
    if (r < bh && i >= from) { if (i >= to) return; if (c) *p |= m; else *p &= ~m; }
    boolean sx = flat, up = !flat;
    e -= b; if (e < 0) { e += a; sx = up = true; }
    if (sx) { if (left) { m <<= 1; if (!m) { m = 1; p--; } } else { m >>= 1; if (!m) { m = 0x80; p++; } } }
    if (up) { p += sy; r += sr; }
  }
}
void lineP(const int16_t *P, uint8_t c) { line(P[0], P[1], P[2], P[3], c); }
// a line as wide as the pen; only its steps from..to-1
void thick(int16_t x, int16_t y, int16_t x1, int16_t y1, uint8_t from, uint8_t to)
{
  if (max(y, y1) + pen <= bt || min(y, y1) >= bt + bh) return;
  const uint8_t dx = abs(x1 - x), dy = abs(y1 - y), a = max(dx, dy); const int8_t sx = x1 < x ? -1 : 1, sy = y1 < y ? -1 : 1;
  int16_t e = dx, f = dy; e = f = a >> 1;
  for (uint8_t i = 0; i <= a && i < to; i++)
  {
    if (i >= from) for (uint8_t j = 0; j < pen; j++) run(y + j, x, x + pen - 1, 1);
    e -= dx; if (e < 0) { e += a; x += sx; }
    f -= dy; if (f < 0) { f += a; y += sy; }
  }
}
// a filled shape without dents: n corners x, y seen from the middle of the screen (60, 48). Strips only.
void poly(const int8_t *P, uint8_t n, uint8_t c)
{
  uint8_t L[BAND], R[BAND]; int8_t lo = 127, hi = -128;
  for (uint8_t i = 1; i < n * 2; i += 2) { lo = min(lo, P[i]); hi = max(hi, P[i]); }
  const int16_t top = (int16_t)bt - 48;                          // the strip's first row, seen from the middle
  if (hi < top || lo >= top + BAND) return;
  memset(L, 255, sizeof L); memset(R, 0, sizeof R);
  const int8_t *a = P + n * 2 - 2, *b = P;
  for (; n; n--, a = b, b += 2)
  {
    const int8_t *u = a, *v = b; if (u[1] > v[1]) { u = b; v = a; }
    int16_t y = u[1]; const int16_t y1 = v[1];
    if (y1 < top || y >= top + BAND) continue;
    const uint8_t xa = u[0] + 124, xb = v[0] + 124, dy = y1 - y; const int16_t dx = (int16_t)xb - xa;     // + 124: never below 0
    if (!dy) { uint8_t *l = L + (y - top), *r = R + (y - top); *l = min(*l, min(xa, xb)); *r = max(*r, max(xa, xb)); continue; }
    const int16_t s = dx < 128 && dx > -128 ? dx * 256 / dy : dx * 128 / dy * 2; uint16_t x = (xa << 8) + 128;
    if (y < top) { x += (uint16_t)s * (uint16_t)(top - y); y = top; }
    uint8_t *l = L + (y - top), *r = R + (y - top); const uint8_t w = dx == 0 ? 0 : ((uint16_t)abs(s) + 192) >> 9;                                // half of what a flat edge covers in a row
    const uint8_t mn = min(xa, xb), mx = max(xa, xb);
    for (; y <= y1 && y < top + BAND; y++, x += s, l++, r++)
    {
      uint8_t p = x >> 8, q = p;
      if (w) { p = p - mn > w ? p - w : mn; q = mx - q > w ? q + w : mx; }
      if (p < *l) *l = p;
      if (q > *r) *r = q;
    }
  }
  for (uint8_t i = 0; i < BAND; i++) if (R[i] >= L[i]) run(bt + i, (int16_t)L[i] - 64, (int16_t)R[i] - 64, c);
}
// a ring from radius ri + 1 to ro (ri = 0: a full disc)
void ring(int16_t cx, int16_t cy, uint8_t ro, uint8_t ri, uint8_t c)
{
  for (uint8_t y = max(cy - ro, (int16_t)bt); y < bt + bh && (int16_t)y <= cy + ro; y++)
  {
    const uint8_t d = abs(y - cy), wo = wide(root(ro, d));
    if (ri && d <= ri) { uint8_t wi = wide(root(ri == ro - 1 ? ro : ri, ri == ro - 1 ? d + 1 : d)); if (wi >= wo) wi = wo - 1; run(y, cx - wo, cx - wi - 1, c); run(y, cx + wi + 1, cx + wo, c); }
    else run(y, cx - wo, cx + wo, c);
  }
}
// n points on a circle, each joined to the j-th next: a star. Moves it from angle a to angle b, line by line (a == b: only draws it)
void polygon(uint8_t r, uint8_t n, uint8_t j, uint16_t a, uint16_t b, uint8_t c = 1)
{
  int16_t P[8]; const uint16_t w = 16384 / n;
  for (uint8_t i = 0; i < n; i++, a += w, b += w)
  {
    pol(P + 4, r, b); pol(P + 6, r, b + j * w);
    if (a != b) { pol(P, r, a); pol(P + 2, r, a + j * w); if (memcmp(P, P + 4, 8)) lineP(P, 0); }
    lineP(P + 4, c);
  }
}

// ---------- an unseen pen: the sigils ----------
int16_t penX, penY, ink, ink0, ink1;                             // ink = pixels drawn so far; only the pixels ink0..ink1-1 are really put down
#define ALL_INK 30000
boolean mirror = false;
void penTo(int16_t x, int16_t y)
{
  if (ink >= ink1) return;
  const int16_t l = max(max(abs(x - penX), abs(y - penY)), 1);
  if (ink + l >= ink0)
  {
    const uint8_t a = ink0 > ink ? ink0 - ink : 0, b = min(ink1 - ink, 255);
    thick(penX, penY, x, y, a, b);
    if (mirror) thick(120 - penX, penY, 120 - x, y, a, b);
  }
  ink += l; penX = x; penY = y;
}
void arc(int16_t cx, int16_t cy, uint8_t rx, uint8_t ry, uint16_t a, int8_t span)   // span: 128 = a whole turn
{
  if (ink1 == ALL_INK && !near(cy, ry + 3)) return;
  const uint8_t n = 6 + ((uint16_t)max(rx, ry) * (uint8_t)abs(span) >> 9) * 2;
  const int16_t d = span * 128 / n;
  for (uint8_t i = 0; i <= n; i++, a += d)
  {
    if (i == n) a += span * 128 - d * n;
    const int16_t x = cx + ((rx * cosP(a) + 64) >> 7), y = cy + ((ry * sinP(a) + 64) >> 7);
    if (i) penTo(x, y); else { penX = x; penY = y; }
  }
}
const int8_t *sg; boolean sgRam;                                 // where the sigil's numbers are read from
int8_t sgByte() { const int8_t v = sgRam ? *sg : (int8_t)pgm_read_byte(sg); sg++; return v; }
void sigilAt(uint8_t k)                                          // sg = the start of sigil k
{
  sgRam = false; sg = (const int8_t *)sigilData;
  while (k--)
    for (uint8_t n = sgByte() & 63; n; n--)
    {
      const uint8_t o = sgByte();
      sg += o == 0x40 ? 3 : o == 0x41 ? 6 : o == 0xC0 ? 2 : (o & 63) * 2;
    }
}
boolean sigil(int16_t from, int16_t to)                          // draws pixels from..to-1 of the sigil at sg; true = that was all of it
{
  const uint8_t h = sgByte(); int8_t P[8];
  ink = 0; ink0 = from; ink1 = to; pen = max((uint8_t)h >> 6, 1);
  for (uint8_t n = h & 63; n; n--)
  {
    if (ink >= ink1) return false;
    const uint8_t o = sgByte();
    if (o < 0x40)                                                // a line through o points
      for (uint8_t i = 0; i < o; i++) { const int8_t x = sgByte(), y = sgByte(); if (i) penTo(x, y); else { penX = x; penY = y; } }
    else if (o < 0x80)                                           // a circle, or a part of an ellipse
    {
      const int8_t x = sgByte(), y = sgByte(); const uint8_t r = sgByte();
      if (o == 0x40) { arc(x, y, wide(r), r, 12288, 64); arc(x, y, wide(r), r, 4096, 64); }
      else { const uint8_t ry = sgByte(), a = sgByte(); arc(x, y, r, ry, a << 6, sgByte()); }
    }
    else if (o < 0xC0)                                           // a curve with 3 or 4 points
    {
      const uint8_t m = o & 7; int8_t lo = 127, hi = -128;
      for (uint8_t i = 0; i < m * 2; i++) { P[i] = sgByte(); if (i & 1) { lo = min(lo, P[i]); hi = max(hi, P[i]); } }
      if (ink1 == ALL_INK && (hi + 3 < bt || lo >= bt + bh)) continue;
      penX = P[0]; penY = P[1];
      for (uint8_t t = 1; t <= 8; t++)
      {
        int16_t Q[8];
        for (uint8_t i = 0; i < m * 2; i++) Q[i] = P[i] * 16;
        for (uint8_t j = m - 1; j; j--) for (uint8_t i = 0; i < j * 2; i++) Q[i] += ((Q[i + 2] - Q[i]) * t) >> 3;
        penTo((Q[0] + 8) >> 4, (Q[1] + 8) >> 4);
      }
    }
    else { const int8_t x = sgByte(), y = sgByte(); if (ink + 5 >= ink0) ring(x, y, 2, 0, 1); ink += 5; }
  }
  return ink < ink1;
}

// ---------- signs drawn with short strokes ----------
// a stroke: 2 bytes, x | y << 3 of each end; + 0x80 on the first byte = the sign's last stroke
#define ST2(a, b, c, d) (a) | (b) << 3, (c) | (d) << 3
#define END(a, b, c, d) (a) | (b) << 3 | 0x80, (c) | (d) << 3
// SPIKE: elder futhark runes; the ones misused as hate symbols are left out
const uint8_t runes[] PROGMEM = {
  ST2(0,8,0,0), ST2(0,0,4,3), END(4,3,4,8),   ST2(0,0,0,8), ST2(0,0,3,2), ST2(3,2,0,4), END(0,4,4,8),   ST2(0,0,0,8), ST2(0,0,3,2), END(3,2,0,4),
  ST2(2,0,2,8), ST2(2,0,4,2), END(2,8,0,6),   ST2(0,0,0,8), ST2(4,0,4,8), ST2(0,0,4,4), END(4,0,0,4),   ST2(0,0,0,8), ST2(4,0,4,8), ST2(0,0,4,8), END(4,0,0,8),
  ST2(0,0,0,8), ST2(0,2,3,4), END(3,4,0,6),   ST2(3,1,0,4), END(0,4,3,7),   ST2(0,0,0,8), ST2(4,0,4,8), END(0,3,4,5),
  ST2(0,0,0,8), ST2(0,0,3,2), ST2(3,2,0,4), ST2(0,4,3,6), END(3,6,0,8),   ST2(0,0,0,8), ST2(0,0,3,3), END(0,3,3,0) };
const uint8_t zodiacSigns[] PROGMEM = {
  ST2(3,6,3,2), ST2(3,2,1,0), ST2(1,0,0,2), ST2(3,2,5,0), END(5,0,6,2),
  ST2(1,0,2,2), ST2(2,2,4,2), ST2(4,2,5,0), ST2(2,2,1,4), ST2(1,4,2,6), ST2(2,6,4,6), ST2(4,6,5,4), END(5,4,4,2),
  ST2(0,0,6,0), ST2(0,6,6,6), ST2(2,0,2,6), END(4,0,4,6),
  ST2(0,2,2,0), ST2(2,0,6,1), ST2(0,2,2,2), ST2(6,4,4,6), ST2(4,6,0,5), END(6,4,4,4),
  ST2(0,4,2,4), ST2(2,4,1,2), ST2(1,2,3,0), ST2(3,0,5,2), ST2(5,2,4,5), END(4,5,6,6),
  ST2(0,0,0,5), ST2(0,1,2,0), ST2(2,0,2,5), ST2(2,1,4,0), ST2(4,0,4,6), ST2(4,2,6,3), END(6,3,3,6),
  ST2(0,6,6,6), ST2(0,4,2,4), ST2(2,4,1,2), ST2(1,2,3,0), ST2(3,0,5,2), ST2(5,2,4,4), END(4,4,6,4),
  ST2(0,0,0,5), ST2(0,1,2,0), ST2(2,0,2,5), ST2(2,1,4,0), ST2(4,0,4,5), ST2(4,5,6,6), END(6,6,6,4),
  ST2(0,6,6,0), ST2(6,0,3,0), ST2(6,0,6,3), END(1,3,3,5),
  ST2(0,0,1,5), ST2(1,5,3,0), ST2(3,0,3,5), ST2(3,5,5,6), ST2(5,6,6,4), END(6,4,4,3),
  ST2(0,2,1,1), ST2(1,1,3,2), ST2(3,2,4,1), ST2(4,1,6,2), ST2(0,5,1,4), ST2(1,4,3,5), ST2(3,5,4,4), END(4,4,6,5),
  ST2(0,0,1,3), ST2(1,3,0,6), ST2(6,0,5,3), ST2(5,3,6,6), END(0,3,6,3) };
// draws the sign at t round (cx, cy); c, s = 256 x its size x cos and sin; ox, oy = its middle. Returns the next sign.
const uint8_t *sign(const uint8_t *t, int16_t cx, int16_t cy, int16_t c, int16_t s, uint8_t ox, uint8_t oy, uint8_t col)
{
  for (;;)
  {
    const uint8_t a = pgm_read_byte(t); int16_t P[4];
    for (uint8_t i = 0; i < 4; i += 2)
    {
      const uint8_t v = pgm_read_byte(t++); const int8_t x = (v & 7) - ox, y = ((v >> 3) & 15) - oy;
      P[i] = cx + ((wide(x * c - y * s) + 128) >> 8); P[i + 1] = cy + ((x * s + y * c + 128) >> 8);
    }
    lineP(P, col);
    if (a & 0x80) return t;
  }
}


//                                                     RITUAL CIRCLE (O1)                                                                    direct
//  A ring of runes turns one way, the star in it the other; the seal in the middle beats slowly.   CV = speed.  Trig = the next star, 5 to 9 points.
const uint8_t *rune(const uint8_t *t, uint16_t q, uint8_t c)
{
  int16_t P[2]; pol(P, 38, q); return sign(t, P[0], P[1], sinP(q) * -45 / 16, cosP(q) * 45 / 16, 2, 4, c);
}
PATTERN ritualCircle()
{
  auto &S = st.circle; direct();
  const uint16_t a = S.a, v = el * (5 + cv * 7 / 3); uint16_t b = S.b;
  const uint8_t k = S.k;
  if (fresh) { ring(60, 48, 46, 45, 1); ring(60, 48, 30, 29, 1); }
  S.a += v; S.b -= v + v * 2 / 5; S.t += el * 104;
  const uint8_t *t = runes;
  for (uint8_t i = 0; i < 11; i++) { const uint16_t q = i * 1489; rune(t, a + q, 0); t = rune(t, S.a + q, 1); }
  ring(60, 48, S.r, S.r - 1, 0);                                 // the old seal's edge off
#define STEP(k) ((k) < 2 ? 2 : (k) < 4 ? 3 : 4)
  if (ev) { polygon(28, k + 5, STEP(k), b, b, 0); if (++S.k > 4) S.k = 0; b = S.b; }
  polygon(28, S.k + 5, STEP(S.k), b, S.b); polygon(28, S.k + 5, STEP(S.k), S.b, S.b);   // moved, then mended where the lines cross
  S.r = (6 * 128 + 2 * sinP(S.t) + 64) >> 7;
  ring(60, 48, S.r - 1, 2, 0); ring(60, 48, S.r, S.r - 1, 1); ring(60, 48, 2, 0, 1);
}

//                                                     SIGIL (O2)                                                                            direct
//  An unseen hand draws a seal nobody has seen before, then the ink burns away.   CV = how fast it draws.  Trig = a new one.
int8_t *sgOut;
void scribePt(int8_t x, int8_t y) { *sgOut++ = 60 + wide(x); *sgOut++ = 48 + y; }
void scribeRing(int8_t x, int8_t y, uint8_t r) { *sgOut++ = 0x40; scribePt(x, y); *sgOut++ = r; st.scribe.s[0]++; }
void scribeLine(int8_t x0, int8_t y0, int8_t x1, int8_t y1) { *sgOut++ = 2; scribePt(x0, y0); scribePt(x1, y1); st.scribe.s[0]++; }
int8_t scribeRnd() { return rndN(11) * 6 - 30; }
PATTERN scribe()
{
  auto &S = st.scribe; direct();
  if (S.done)
  {
    S.hold += el; if (S.hold > 240) S.on = 0;
    else if (S.hold > 110) for (uint16_t n = el * 130; n; n--) { const uint8_t x = rndN(120); run(rndN(96), x, x, 0); }
  }
  if (!S.on || ev)
  {
    TV.clear_screen();
    S.on = 1; S.done = S.hold = 0; S.p = 0; S.mir = rnd8() < 192; S.s[0] = 0x40; sgOut = S.s + 1; scribeRing(0, 0, 43);
    if (S.mir) scribeLine(0, -34, 0, 34);
    for (uint8_t k = S.mir ? 2 : 3; k; k--)
    {
      int8_t x = S.mir ? 0 : scribeRnd(), y = scribeRnd();
      for (uint8_t j = 2 + (rnd8() & 1); j; j--)
      {
        int8_t u = S.mir ? 2 + rndN(5) * 6 : scribeRnd(), v = scribeRnd();
        if (abs(u - x) + abs(v - y) < 11) u = min(30, u + 12);
        if (u * u + v * v > 1296) { u = u * 3 / 4; v = v * 3 / 4; }
        scribeLine(x, y, u, v); x = u; y = v;
      }
      const uint8_t e = rndN(3);
      if (e == 1) { scribeLine(x - 5, y, x + 5, y); scribeLine(x, y - 5, x, y + 5); }
      else { scribeRing(x, y, 5); if (e) scribeRing(x, y, 2); }
    }
  }
  if (S.done) return;
  const int16_t p = S.p >> 3; S.p += el * (3 + cv * 5 / 4);
  sgRam = true; sg = S.s; mirror = S.mir; S.done = sigil(p, S.p >> 3); mirror = false;
}

//                                                     ZODIAC WHEEL (O9)                                                                     direct
//  The twelve signs turn; six planets wander inside, joined by a line when they stand at a lucky (or unlucky) angle.   CV = speed.  Trig = a new horoscope.
const uint8_t planetV[6] PROGMEM = { 21, 15, 11, 8, 6, 4 };
const uint8_t *house(const uint8_t *t, uint16_t a, uint16_t b)  // a dividing line and the sign after it, moved from a to b; nothing blinks that didn't move
{
  int16_t P[8];
  for (uint8_t i = 0; i < 2; i++) { const uint16_t q = i ? b : a; pol(P + i * 4, 35, q); pol(P + i * 4 + 2, 44, q); }
  if (fresh || memcmp(P, P + 4, 8)) { if (!fresh) lineP(P, 0); lineP(P + 4, 1); }
  pol(P, 40, a + 683); pol(P + 2, 40, b + 683);
  if (fresh || memcmp(P, P + 2, 4)) { if (!fresh) sign(t, P[0], P[1], 278, 0, 3, 3, 0); return sign(t, P[2], P[3], 278, 0, 3, 3, 1); }
  while (!(pgm_read_byte(t) & 0x80)) t += 2;
  return t + 2;
}
void aspect(uint16_t a, uint16_t b, uint8_t c)
{
  uint16_t d = (a - b) & 16383; if (d > 8192) d = 16384 - d;
  d += 261;                                                      // 60, 90, 120 or 180 degrees, give or take 6
  if ((d >= 2731 && d < 3253) || (d >= 4096 && d < 4618) || (d >= 5461 && d < 5983) || d >= 8192) { int16_t P[4]; pol(P, 27, a); pol(P + 2, 27, b); lineP(P, c); }
}
PATTERN zodiac()
{
  auto &S = st.zodiac; direct();
  uint16_t o[6]; const uint16_t a = S.a, v = el * (3 + cv * 7 / 5); int16_t P[2];
  if (fresh) { ring(60, 48, 47, 46, 1); ring(60, 48, 33, 32, 1); }
  memcpy(o, S.p, sizeof o); S.a += v;
  for (uint8_t i = 0; i < 6; i++) { if (ev || fresh) S.p[i] = rnd8() << 6 | rnd8(); else S.p[i] -= v * pgm_read_byte(&planetV[i]) >> 3; }
  const uint8_t *t = zodiacSigns;
  for (uint8_t i = 0; i < 12; i++) { const uint16_t q = i * 1365; t = house(t, a + q, S.a + q); }
  for (uint8_t i = 1; i < 6; i++) for (uint8_t j = 0; j < i; j++) { if (!fresh) aspect(o[i], o[j], 0); aspect(S.p[i], S.p[j], 1); }
  for (uint8_t i = 0; i < 6; i++)
  {
    if (!fresh) { pol(P, 27, o[i]); ring(P[0], P[1], 2 + i % 3, 0, 0); }
    const uint8_t r = 1 + i % 3; pol(P, 27, S.p[i]);
    if (r > 1) ring(P[0], P[1], r, r - 1, 0);
    ring(P[0], P[1], r + 1, r, 1); if (r > 1) ring(P[0], P[1], r - 1, 0, 1); else run(P[1], P[0] - 1, P[0] + 1, 0);
  }
  ring(60, 48, 5, 4, 1); run(48, 60, 60, 1);
}

//                                                     OUROBOROS (O10)                                                                       strips
//  The snake that eats itself.   CV = how fast it swallows.  Trig = the ring twists into a figure eight, and back.
#define SNAKE 30
PATTERN ouroboros()
{
  auto &S = st.snake; int8_t *p = S.p[0];
  if (bt == UPDATE)
  {
    if (ev) S.to = !S.to;
    const uint16_t v = el * (10 + cv * 13 / 4); S.a += v; S.u += v * 5;
    S.e += ((S.to ? 1024 : 0) - S.e) / 8 * el / 5;
    const uint8_t e = S.e >> 4;                                  // 0 = a ring, 64 = an eight
    for (uint8_t i = 0; i < SNAKE; i++, p += 4)                  // each point of the body: its left and right side
    {
      const uint16_t q = S.a - i * 535; const int16_t c = cosP(q), s = sinP(q), rx = 34 + (12 * e >> 6), ry = 34 - (34 * e >> 6), r8 = 58 * e >> 6;
      const int16_t x = wide(c) * rx >> 7, y = (s * ry + (s * c >> 7) * r8) >> 7;
      const int16_t dx = -(wide(s) * rx >> 7), dy = (c * ry + ((c * c - s * s) >> 7) * r8) >> 7;     // which way the body runs
      const uint8_t u = abs(dx), k = abs(dy), l = max(max(u, k) + (min(u, k) * 3 >> 3), 1), w = i < 2 ? 52 : i < 3 ? 44 : 48 - i * i / 20;
      const int8_t nx = -dy * w / l / 8, ny = dx * w / l / 8;
      p[0] = x + nx; p[1] = y + ny; p[2] = x - nx; p[3] = y - ny;
    }
    return;
  }
  const uint8_t f = S.u >> 11;                                   // the scales slide: 0..31 of the way to the next point
  for (int8_t i = SNAKE - 2; i >= 0; i--)
  {
    p = S.p[i];
    if (max(max(p[1], p[3]), max(p[5], p[7])) + 51 < bt || min(min(p[1], p[3]), min(p[5], p[7])) + 45 >= bt + BAND) continue;
    const int8_t Q[8] = { p[0], p[1], p[2], p[3], p[6], p[7], p[4], p[5] };
    poly(Q, 4, 0);
    line(60 + p[0], 48 + p[1], 60 + p[4], 48 + p[5], 1); line(60 + p[2], 48 + p[3], 60 + p[6], 48 + p[7], 1);
    if (i > 1 && i < SNAKE - 4)
    {
      int8_t m[4]; for (uint8_t j = 0; j < 4; j++) m[j] = p[j] + ((p[j + 4] - p[j]) * f >> 5);
      const uint8_t x = 60 + (m[0] + m[2]) / 2 + (p[4] - p[0] + p[6] - p[2]) / 5, y = 48 + (m[1] + m[3]) / 2 + (p[5] - p[1] + p[7] - p[3]) / 5;
      line(60 + m[0], 48 + m[1], x, y, 1); line(60 + m[2], 48 + m[3], x, y, 1);
    }
  }
  p = S.p[0];                                                    // the head: forward = across, turned
  const int8_t nx = (p[0] - p[2]) / 2, ny = (p[1] - p[3]) / 2, x = p[0] - nx, y = p[1] - ny, hx = x + ny * 3 / 2, hy = y - nx * 3 / 2;
  const int8_t H[8] = { p[0], p[1], (int8_t)(hx + nx / 2), (int8_t)(hy + ny / 2), (int8_t)(hx - nx / 2), (int8_t)(hy - ny / 2), p[2], p[3] };
  poly(H, 4, 0);
  for (uint8_t i = 0; i < 6; i += 2) line(60 + H[i], 48 + H[i + 1], 60 + H[i + 2], 48 + H[i + 3], 1);
  ring(60 + x + nx / 2, 48 + y + ny / 2, 1, 0, 1); ring(60 + x - nx / 2, 48 + y - ny / 2, 1, 0, 1);
}

//                                                     CHAOS STAR (O13d; and the ringed one on the title)                                    strips
//  Eight broad arrows on a heavy round hub with a hole.   CV = how far the arrows reach.  Trig = they fly off and eight new ones grow.
struct StarT { uint8_t lo, len, head, hw, sw, hub, hole; };
const StarT starT[2] PROGMEM = { { 12, 34, 18, 12, 4, 20, 7 }, { 0, 20, 5, 5, 2, 0, 3 } };
void arrow(const int8_t *p) { poly(p, 4, 1); poly(p + 8, 3, 1); }   // 4 corners of the shaft, 3 of the head
void starShape(uint8_t k, uint16_t a, uint8_t g, uint8_t out)    // works out the arrows. g = how far they have grown, 64 = all the way; out = how far they have flown
{
  StarT T; memcpy_P(&T, &starT[k], sizeof T); int8_t *p = st.star.p[0];
  const uint8_t tip = T.lo + (T.len * g + 32) / 64 + out, base = tip - T.head * g / 64, h = (T.hw * g + 32) / 64;
  const uint8_t r[7] = { out, base, base, out, tip, base, base }; const int8_t w[7] = { (int8_t)-T.sw, (int8_t)-T.sw, (int8_t)T.sw, (int8_t)T.sw, 0, (int8_t)-h, (int8_t)h };
  st.star.out = out;
  for (uint8_t i = 0; i < 8; i++, a += 2048)
  {
    const int16_t c = sinP(a), s = -cosP(a);
    for (uint8_t j = 0; j < 7; j++) { *p++ = (wide(c * r[j] - s * w[j]) + 64) >> 7; *p++ = (s * r[j] + c * w[j] + 64) >> 7; }
  }
}
PATTERN star()
{
  auto &S = st.star;
  if (bt == UPDATE)
  {
    S.a += el * 8; if (ev && !S.b) S.b = 8;
    if (S.b) for (uint8_t i = el; i; i--) { S.b += S.b / 12 + 5; if (S.b > 950) { S.b = 0; S.g = 0; break; } }
    S.g += ((37 + cv * 27 / 28) * 16 - S.g) * el / 11;
    starShape(0, S.a, S.g >> 4, S.b >> 4); return;
  }
  for (uint8_t i = 0; i < 8; i++) arrow(S.p[i]);
  ring(60, 48, 20, S.out ? 0 : 7, 1);
  if (!S.out) ring(60, 48, 7, 0, 0);
}

//                                                     CHAOS SPHERE (O14)                                                                    strips
//  The eight arrows in 3D, sticking out of a black globe.   CV = how fast it tumbles.  Trig = they stab outward and it changes direction.
PATTERN chaosSphere()
{
  auto &S = st.sphere;
  if (bt == UPDATE)
  {
    if (ev) { S.k = 255; S.neg = !S.neg; }
    for (uint8_t i = el; i; i--) S.k -= (S.k + 24) / 25;
    const int16_t v = el * (10 + cv * 15 / 4); S.a += S.neg ? -v : v; S.b += v * 5 / 8;
    const int16_t ca = cosP(S.a), sa = sinP(S.a), cb = cosP(S.b), sb = sinP(S.b); int8_t *q = S.p[0]; S.front = 0;
    for (uint8_t i = 0; i < 8; i++)
    {
      const int8_t X0 = i & 1 ? 73 : -73, Y0 = i & 2 ? 73 : -73, Z0 = i & 4 ? 73 : -73;  // 127 = 1
      const int16_t x = (X0 * ca - Z0 * sa) >> 7, Z = (X0 * sa + Z0 * ca) >> 7, y = (Y0 * cb - Z * sb) >> 7, z = (Y0 * sb + Z * cb) >> 7;
      const uint8_t p = 64 + z * 14 / 127, L = (44 + S.k * 5 / 255) * p / 64;            // nearer = bigger
      const int8_t x1 = wide(x * L) >> 7, y1 = y * L >> 7, x0 = wide(x * 19) >> 7, y0 = y * 19 >> 7, dx = x1 - x0, dy = y1 - y0;
      const uint8_t u = abs(dx), w = abs(dy), l = max(max(u, w) + (min(u, w) * 3 >> 3), 1), h = min(10 * p / 64, l), f = z > 0 ? 4 : 3;
      const int8_t bx = x1 - dx * h / l, by = y1 - dy * h / l, wx = dy * h * 5 / 8 / l, wy = dx * h * 5 / 8 / l, sx = dy * f / 2 / l, sy = dx * f / 2 / l;
      const int8_t N[14] = { (int8_t)(x0 - sx), (int8_t)(y0 + sy), (int8_t)(bx - sx), (int8_t)(by + sy), (int8_t)(bx + sx), (int8_t)(by - sy), (int8_t)(x0 + sx), (int8_t)(y0 - sy),
        x1, y1, (int8_t)(bx - wx), (int8_t)(by + wy), (int8_t)(bx + wx), (int8_t)(by - wy) };
      memcpy(q, N, 14); q += 14; if (z > 0) S.front |= 1 << i;
    }
    return;
  }
  for (uint8_t f = 0; f < 2; f++)
  {
    for (uint8_t i = 0, m = S.front; i < 8; i++, m >>= 1) if ((m & 1) == f) arrow(S.p[i]);
    if (!f) { ring(60, 48, 19, 0, 0); ring(60, 48, 20, 19, 1); }
  }
}

//                                                     DEE'S MONAD (O15)                                                                     strips
//  John Dee's Hieroglyphic Monad (1564), drawn stroke by stroke; then it turns in the dark.   CV = how fast it turns.  Trig = drawn again.
//  The table is its right half (x, y from the middle; 127 = lift the pen): the sun, the moon, the cross, the fire.
const int8_t monadHalf[] PROGMEM = { 0,-35, 6,-34, 11,-33, 16,-30, 20,-27, 23,-23, 25,-18, 25,-13, 25,-8, 23,-3, 20,1, 16,4, 11,7, 6,8, 0,9, 127,0, 25,-42, 25,-38, 23,-34, 21,-30, 17,-27, 14,-24, 9,-23, 5,-21, 0,-21, 127,0, 0,9, 0,41, 127,0, 0,20, 25,20, 127,0, 0,41, 1,38, 2,35, 5,32, 9,31, 13,30, 17,31, 20,32, 23,35, 25,38, 25,41, 127,0 };
#define MONAD_SEGS 34
PATTERN monad()
{
  auto &S = st.monad;
  if (bt == UPDATE)
  {
    if (ev) S.p = S.a = 0;
    if (S.p < MONAD_SEGS * 12) S.p += el; else S.a += el * (13 + cv * 21 / 5);
    return;
  }
  const int16_t sq = cosP(S.a); const uint8_t w = max(abs(sq) * 5 / 127, 1);
  for (int8_t d = -4; d <= 4; d++) { const uint8_t r = root(4, abs(d)) * w / 4; run(36 + d, 60 - r, 60 + r, 1); }
  uint8_t n = S.p / 12; const uint8_t part = S.p % 12; int8_t ox = 127, oy = 0; pen = 3;
  for (const int8_t *t = monadHalf; t < monadHalf + sizeof monadHalf; t += 2)
  {
    const int8_t x = pgm_read_byte(t), y = pgm_read_byte(t + 1);
    if (x != 127 && ox != 127)
    {
      if (near(48 + (oy + y) / 2, 20))
      {
        const int16_t a = (ox * sq + 64) >> 7, b = (x * sq + 64) >> 7; uint8_t to = 255;
        if (!n) to = max(abs(b - a), abs(y - oy)) * part / 12;
        thick(59 + a, 47 + oy, 59 + b, 47 + y, 0, to); if (ox || x) thick(59 - a, 47 + oy, 59 - b, 47 + y, 0, to);
      }
      if (!n--) return;
    }
    ox = x; oy = y;
  }
}

//                                                     THE MOON (O17 engraved; O16 minimal)
//  CV = how fast the month goes by.  Trig = a total eclipse, down to a thin ring: one from the left, the next from the right.
//  The month then goes the same way as the last eclipse, so the dark never comes back in where the shadow just left.
void moon(uint8_t gap)
{
  auto &S = st.moon;
  if (bt == UPDATE)
  {
    if (ev && !S.e) { S.e = 1; S.right = !S.right; }
    if (S.e) { const uint16_t o = S.e; S.e += el * (98 + cv * 7); if (S.e < o) { S.e = 0; S.p = 32768U; S.hold = 150; } }
    else if (S.hold) S.hold -= min(S.hold, el);                  // full for a moment after the eclipse
    else { const uint16_t v = el * (26 + cv * 12); S.p += S.right ? -v : v; }
    return;
  }
  const uint16_t p = S.e ? 32768U : S.p; const int16_t k = cosP(p >> 2); int16_t ex = wide((int16_t)((S.e >> 8) * 21 / 32) - 84); if (!S.right) ex = -ex;
  for (uint8_t y = bt; y < bt + BAND; y++)
  {
    const uint8_t d = abs(y - 48); if (d > 37 || y % gap) continue;
    const int16_t w = wide(root(37, d)), m = (w * k + 64) >> 7;    // the same width on both sides
    if (p < 32768U) run(y, 60 + m, 60 + w, 1); else run(y, 60 - w, 60 - m, 1);
    if (S.e && d < 37) { const int16_t e = wide(root(36, d)); run(y, 60 + ex - e, 60 + ex + e, 0); }
  }
  if (S.e && abs(ex) < 3) ring(60, 48, 38, 37, 1);
}
PATTERN moonEngraved() { moon(3); }
PATTERN moonMinimal() { moon(1); }

//                                                     SEAL OF TRUTH (O18)                                                                   direct
//  After Dee's Sigillum Dei Aemeth.   CV = how fast the layers turn.  Trig = the seven-pointed star changes.
void ticks(uint16_t a, uint16_t b)
{
  int16_t P[8];
  for (uint8_t i = 0; i < 40; i++, a += 410, b += 410)
  {
    const uint8_t r = i & 3 ? 43 : 42;
    for (uint8_t c = 0; c < 8; c += 4) { const uint16_t q = c ? b : a; const int16_t k = cosP(q), s = sinP(q); pt(P + c, 48, k, s, r, 0); pt(P + c + 2, 48, k, s, 45, 0); }
    if (memcmp(P, P + 4, 8)) { lineP(P, 0); lineP(P + 4, 1); } else if (fresh) lineP(P, 1);
  }
}
void sealStars(uint8_t j, uint16_t a, uint16_t b, uint8_t c)
{
  polygon(39, 7, 1, a + 12288, b + 12288, c); polygon(35, 7, j ? 3 : 2, 12288 - a, 12288 - b, c);
  if (!j) polygon(20, 7, 1, a * 2 + 12288, b * 2 + 12288, c);
  polygon(j ? 7 : 17, 5, 2, 12288 - a * 2, 12288 - b * 2, c);
}
PATTERN sealOfTruth()
{
  auto &S = st.seal; direct();
  if (fresh) { ring(60, 48, 47, 46, 1); ring(60, 48, 41, 40, 1); }
  uint16_t a = S.a; S.a += el * (3 + cv * 13 / 8);
  ticks(-(a / 2), -(S.a / 2));
  if (ev) { sealStars(S.j, a, a, 0); S.j = !S.j; a = S.a; }
  sealStars(S.j, a, S.a, 1); sealStars(S.j, S.a, S.a, 1);        // moved, then mended where the lines cross
}

//                                                     YOUR SIGILS (O28)                                                                     direct
//  SPIKE's 72, each drawn by an unseen pen.   CV = how far it splits in two.  Trig = the next one.
//  Odd and even rows pull apart into two ghosts, which breathe and close again (SPIKE's pick G3, mock-ups/sigil_glitch.html). The rows are
//  moved on the screen itself, one pixel at a time; what slid off the edge is drawn again when the rows come back.
void roll(uint8_t y, int8_t n)                                   // row y, n pixels to the right (n < 0: to the left)
{
  uint8_t *const p = display.screen + y * 15; st.sigils.t[y] += n;
  for (; n > 0; n--) { uint8_t c = 0; for (uint8_t i = 0; i < 15; i++) { const uint8_t v = p[i]; p[i] = v >> 1 | c; c = v << 7; } }
  for (; n < 0; n++) { uint8_t c = 0; for (uint8_t i = 15; i--;) { const uint8_t v = p[i]; p[i] = v << 1 | c; c = v >> 7; } }
}
PATTERN yourSigils()
{
  auto &S = st.sigils; direct();
  if (ev) { TV.clear_screen(); S.p = 0; if (++S.k >= SIGILS) S.k = 0; }
  S.w += el * 180;
  const int8_t A = (cv * cv / 56) * (77 + sinP(S.w) * 2 / 5) >> 7;                       // half the split: 0..14 pixels
  for (uint8_t y = numShown ? 7 : 0; y < 96; y++)
  {
    const int8_t d = (y & 1 ? -A : A) - S.t[y];
    if (abs(S.t[y]) > A) redo = true;                            // coming back
    roll(y, d > 8 ? 2 : d < -8 ? -2 : d > 0 ? 1 : d < 0 ? -1 : 0);
  }
  tear = S.t; sigilAt(S.k);
  if (redo) { sigil(0, S.p >> 1); sigilAt(S.k); }                // what the pattern number covered, or slid off the edge
  if (S.p < 3000) { const int16_t p = S.p >> 1; S.p += el * 9; if (sigil(p, S.p >> 1)) S.p = 3000; }
  tear = 0;
}

//                                                     WHEELS WITHIN WHEELS (O32)                                                            strips
//  Three great spiked rings turning inside each other.   CV = speed.  Trig = they lock into one plane, then break apart again.
PATTERN wheels()
{
  auto &S = st.wheels;
  if (bt == UPDATE)
  {
    if (ev) S.h = 100;
    S.h -= min(S.h, el);
    S.o += ((S.h ? 0 : 1024) - S.o) / 8 * el / 3;
    const int16_t v = el * (10 + cv * 15 / 4); int8_t *p = S.p[0][0];
    for (uint8_t k = 0; k < 3; k++)
    {
      const int16_t u = k ? k == 1 ? -v * 3 / 4 : v * 9 / 16 : v; S.a[k] += u; S.q[k] += u * 4 / 5;
      const int16_t t = (S.o >> 4) * (171 + 57 * k) >> 8;        // how far it tips
      const int16_t A = sinP(S.a[k]) * t / 2, B = sinP(S.q[k] + k * 2868) * t / 2, ca = cosP(A), sa = sinP(A), cb = cosP(B), sb = sinP(B), ss = sa * sb >> 7;
      uint16_t w = S.a[k] / 2;
      for (uint8_t i = 0; i < 10; i++, w += 819)                 // half of it: the other half is the same, turned round the middle
      { const int16_t c = cosP(w), s = sinP(w); *p++ = (c * cb - s * ss) >> 7; *p++ = s * ca >> 7; }
    }
    return;
  }
  const int8_t *p = S.p[0][0];
  for (uint8_t k = 0; k < 3; k++, p += 20)
  {
    const uint8_t R = 44 - k * 11; int8_t o[4];
    for (uint8_t i = 0; i <= 10; i++)
    {
      const int8_t *q = p + (i == 10 ? 0 : i * 2); int8_t x = q[0], y = q[1], n[4]; if (i == 10) { x = -x; y = -y; }
      n[0] = (wide(x * R) + 64) >> 7; n[1] = (y * R + 64) >> 7; n[2] = (wide(x * (R - 5)) + 64) >> 7; n[3] = (y * (R - 5) + 64) >> 7;
      if (i)
        for (uint8_t f = 0; f < 2; f++)
        {
          if (max(max(o[1], n[1]), max(o[3], n[3])) + 51 >= bt && min(min(o[1], n[1]), min(o[3], n[3])) + 45 < bt + BAND) {
          line(60 + o[0], 48 + o[1], 60 + n[0], 48 + n[1], 1); line(60 + o[2], 48 + o[3], 60 + n[2], 48 + n[3], 1);
          if (i & 1) line(60 + n[2], 48 + n[3], 60 + n[0] + (i & 2 ? (x * 3 >> 7) : 0), 48 + n[1] + (i & 2 ? (y * 3 >> 7) : 0), 1); }
          for (uint8_t j = 0; j < 4; j++) { o[j] = -o[j]; n[j] = -n[j]; }
          x = -x; y = -y;
        }
      memcpy(o, n, 4);
    }
  }
  ring(60, 48, 5, 0, 1);
}

//                                                     THE BLADE (O35)                                                                       strips
//  A ritual dagger hangs point down over the circle.   CV = how fast it turns.  Trig = it drops.
void oval(uint8_t rx, uint8_t ry)                                // lying round (60, 86)
{
  for (uint8_t y = max(bt, 86 - ry); y < bt + BAND && y <= 86 + ry; y++)
  {
    const uint8_t d = abs(y - 86), a = (uint16_t)root(127, d * 127 / ry) * rx / 127, b = d == ry ? 0 : (uint16_t)root(127, (d + 1) * 127 / ry) * rx / 127, c = min(b + 1, a);
    run(y, 60 - a, 60 - c, 1); run(y, 60 + c, 60 + a, 1); if (d == ry) run(y, 60 - a, 60 + a, 1);
  }
}
PATTERN blade()
{
  auto &S = st.blade;
  if (bt == UPDATE)
  {
    if (ev && !S.v && !S.w) S.v = 4;
    for (uint8_t n = el; n; n--)
    {
      if (S.v) { S.v += 4; S.y += S.v; if (S.y > 272) { S.y = 272; S.v = 0; S.w = 90; S.r = 5; } }
      else if (S.w) S.w--; else S.y -= (S.y + 39) / 40;
      if (S.r) { S.r += 2; if (S.r > 100) S.r = 0; }
    }
    if (!S.w) S.a += el * (13 + cv * 11 / 2);
    return;
  }
  oval(40, 8); oval(34, 6); if (S.r) oval(wide(S.r), S.r / 5);
  const int16_t c = cosP(S.a), n = sinP(S.a); const uint8_t a = abs(c), g = max(a * 17 / 127, 3), y = 3 + (S.y >> 4); const int8_t w = max(a * 7 / 127, 1), v = w * 4 / 5, t = y - 48;
  const int8_t P[10] = { (int8_t)-w, (int8_t)(t + 24), w, (int8_t)(t + 24), v, (int8_t)(t + 52), 0, (int8_t)(t + 68), (int8_t)-v, (int8_t)(t + 52) }; poly(P, 5, 1);
  int8_t e = n * w / 180; if (c < 0) e = -e;
  if (w > 2) line(60 + e, y + 26, 60, y + 62, 0);
  for (uint8_t i = 0; i < 5; i++) run(y + 20 + i, 60 - g + i / 2, 60 + g - i / 2, 1);     // the guard
  for (uint8_t i = 6; i < 20; i++) run(y + i, 58, 62, i % 3 != 2);                        // the grip
  ring(60, y + 4, 4, 2, 1);
}

//                                                     TOTALITY (O37)                                                                        direct
//  The sun goes black: a perfect dark disc with white fire streaming away from it.   CV = how far the fire reaches.  Trig = a blinding flare at the edge.
//  Each flame lies on its own fixed line, so only the piece it grows or shrinks by is drawn.
void flame(uint8_t i, uint8_t from, uint8_t to, uint8_t c)       // 0..255 = from the edge to 47 pixels out
{
  int16_t P[4]; const uint16_t q = i * 227 + i * 5 / 9; const int16_t k = cosP(q), s = sinP(q);
  pt(P, 48, k, s, 26, 0); pt(P + 2, 48, k, s, 47, 0);
  const uint8_t n = max(abs(P[2] - P[0]), abs(P[3] - P[1])) + 1;
  line(P[0], P[1], P[2], P[3], c, from * n >> 8, to * n >> 8);
}
void flare(uint8_t b, uint16_t q, uint8_t c)
{
  int16_t P[2]; pol(P, 24, q); const uint8_t l = b * 39 / 255, h = b * 20 / 255, w = b * 3 / 255;
  ring(P[0], P[1], b * 8 / 255, 0, c);
  for (int8_t d = -h; d <= (int8_t)h; d++) { const uint8_t a = abs(d), u = max(a <= w ? l - (uint16_t)l * a / (w + 1) : 0, w * (h - a) / max(h, 1)); run(P[1] + d, P[0] - u, P[0] + u, c); }
}
PATTERN totality()
{
  auto &S = st.sun; direct();
  const uint8_t b = S.b; const uint16_t f = 60 + cv * 10;
  if (fresh) ring(60, 48, 25, 23, 1);
  if (b > 12) flare(b, S.q, 0);
  if (ev) { S.b = 255; S.q = rnd8() << 6; }
  for (uint8_t i = el; i; i--) S.b -= (S.b + 49) / 50;
  S.t += el * 39; S.t2 += el * 66;
  for (uint8_t i = 0; i < 72; i++)
  {
    const uint16_t q = i * 227 + i * 5 / 9; const uint8_t w = 100 + (sinP(q * 3 + S.t) * 56 + sinP(q * 7 - S.t2) * 44) / 128, o = b > 12 ? 0 : S.r[i], r = S.r[i];
    S.r[i] += ((int16_t)min((w * (uint16_t)(140 + rndN(154)) >> 9) * f >> 7, 250U) - r) * (int16_t)el / 7;
    if (S.r[i] >= o) flame(i, o, S.r[i], 1); else flame(i, S.r[i], o, 0);
    if (b > 12 && r > S.r[i]) flame(i, S.r[i], r, 0);
  }
  if (b > 12) ring(60, 48, 25, 23, 1);
  if (S.b > 12) flare(S.b, S.q, 1);
}

//                                                     LABYRINTH (O41)                                                                       direct
//  Seven walls turning against each other round a dark centre.   CV = speed.  Trig = every gate lines up, and something runs to the middle.
//  Nothing is taken off and put back: each pixel of a wall goes straight to what it must be, so the openings don't flicker.
void crossWalls(uint8_t R, uint16_t a, uint16_t b)               // the two cross walls behind wall R, moved from a to b
{
  for (uint8_t k = 0; k < 2; k++)
  {
    int16_t P[8]; a += 5475 + k * 521; b += 5475 + k * 521;
    pol(P, R - 3, a); pol(P + 2, R - 5, a); pol(P + 4, R - 3, b); pol(P + 6, R - 5, b);
    if (memcmp(P, P + 4, 8)) { lineP(P, 0); lineP(P + 4, 1); } else if (fresh) lineP(P, 1);
  }
}
void gate(uint8_t R, uint16_t a, uint16_t b)                     // the opening in wall R, moved from a to b
{
  int16_t P[4]; pol(P, R, a); pol(P + 2, R, b); const int16_t c = cosP(b), s = sinP(b);
  const uint8_t x0 = max(min(P[0], P[2]) - 7, 0), x1 = min(max(P[0], P[2]) + 7, 119), y1 = min(max(P[1], P[3]) + 6, 95);
  for (uint8_t y = max(min(P[1], P[3]) - 6, 0); y <= y1; y++)
  {
    const int8_t v = y - 48; const uint8_t d = abs(v); if (d > R) continue;
    const uint8_t wo = wide(root(R, d)), wi = d <= R - 2 ? wide(root(R - 2, d)) + 1 : 0;
    for (uint8_t x = x0; x <= x1; x++)
    {
      const int8_t u = x - 60; const uint8_t w = abs(u); if (w < wi || w > wo) continue;
      const int8_t t = u - u / 8;                                // back from the TV's wide pixels
      run(y, x, x, abs(c * v - s * t) > 580 || c * t + s * v < 0);
    }
  }
}
PATTERN labyrinth()
{
  auto &S = st.maze; direct();
  const uint8_t h = S.h;
  if (fresh) for (uint8_t i = 0; i < 7; i++) { S.q[i] = rnd8() << 6; ring(60, 48, 46 - i * 6, 44 - i * 6, 1); }
  if (ev) S.h = 160;
  S.h -= min(S.h, el);
  const int16_t v = el * (5 + cv * 14 / 5);
  for (uint8_t i = 0; i < 7; i++)
  {
    const uint8_t R = 46 - i * 6; const uint16_t q = S.q[i];
    if (S.h > 24) S.q[i] += (int16_t)((12288 - q) << 2) / 48 * (int16_t)el;               // the short way round to the top
    else { const int16_t u = v * (13 - i) / 8; S.q[i] += i & 1 ? -u : u; }
    if (S.q[i] == q && !fresh) continue;
    if (i < 6) crossWalls(R, q, S.q[i]);
    gate(R, q, S.q[i]);
  }
  const uint8_t y = S.h > 24 && S.h < 96 ? 1 + (96 - S.h) * 2 / 3 : 0;                    // the runner: its new place, then what is left of the old one
  for (uint8_t j = 0; j < 14 && j < y; j++) { run(y - j, 58, 61, j < 5); run(y - j, 59, 60, 1); }
  if (h > 24 && h < 96) { const uint8_t o = 1 + (96 - h) * 2 / 3; for (uint8_t j = 0; j < 14 && j < o; j++) if (!y || o - j + 14 <= y) run(o - j, 58, 61, 0); }
  if (S.h && S.h <= 24) ring(60, 48, 8 - S.h / 4, 0, 1); else if (h && h <= 24) ring(60, 48, 8, 0, 0);
}

// ---------- the menu ----------
typedef void (*Pat)();
struct Item { Pat f; uint8_t every; };                           // every: with no trig, an event by itself each `every` x 20 video frames
const Item menu[] PROGMEM = {
  { star, 42 }, { yourSigils, 26 }, { ritualCircle, 42 }, { moonEngraved, 90 }, { ouroboros, 48 },
  { zodiac, 60 }, { chaosSphere, 42 }, { monad, 90 }, { sealOfTruth, 48 }, { scribe, 255 },
  { totality, 36 }, { labyrinth, 42 }, { wheels, 42 }, { blade, 42 }, { moonMinimal, 90 } };
#define MENU_LAST 14

void patternNumber();                                            // (in the .ino)
void render(Pat f, uint8_t from)                                 // the strips from row `from` down
{
  bh = BAND; buf = band;
  for (bt = from; bt < 96; bt += BAND) { memset(band, 0, sizeof band); f(); if (!bt) patternNumber(); memcpy(display.screen + bt * 15, band, sizeof band); }
}
#endif
