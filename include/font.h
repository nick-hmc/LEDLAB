// Letters van 4 breed en 7 hoog voor de modus Tekst.
// Elk hex-cijfer is een rij van boven naar beneden; de 4 bits zijn de kolommen
// van links naar rechts. Voorbeeld: L = 888888F.
#pragma once
#include <stdint.h>

static const int GLYPH_ROWS = 7;
struct Glyph { char ch; uint32_t rows; };
static const Glyph FONT[] = {
  { 'A', 0x699F999 }, { 'B', 0xE99E99E }, { 'C', 0x6988896 }, { 'D', 0xE99999E },
  { 'E', 0xF88E88F }, { 'F', 0xF88E888 }, { 'G', 0x698B996 }, { 'H', 0x999F999 },
  { 'I', 0xF66666F }, { 'J', 0x1111996 }, { 'K', 0x99ACA99 }, { 'L', 0x888888F },
  { 'M', 0x9FF9999 }, { 'N', 0x9DDBB99 }, { 'O', 0x6999996 }, { 'P', 0xE99E888 },
  { 'Q', 0x69999A5 }, { 'R', 0xE99EA99 }, { 'S', 0x788611E }, { 'T', 0xF666666 },
  { 'U', 0x9999996 }, { 'V', 0x9999966 }, { 'W', 0x9999FF9 }, { 'X', 0x9966699 },
  { 'Y', 0x9996666 }, { 'Z', 0xF12248F }, { '0', 0x69BFD96 }, { '1', 0x2622227 },
  { '2', 0x691248F }, { '3', 0xE11611E }, { '4', 0x999F111 }, { '5', 0xF88E11E },
  { '6', 0x688E996 }, { '7', 0xF112244 }, { '8', 0x6996996 }, { '9', 0x6997116 },
  { '!', 0x6666606 }, { '?', 0x6912202 }, { '.', 0x0000066 }, { '-', 0x000F000 },
  { '+', 0x006F600 }, { ':', 0x0660660 }, { '\'', 0x6600000 }, { '/', 0x1122488 },
  { '*', 0x09FF660 },
};

// Rijen van een letter; 0 = leeg of onbekend teken
inline uint32_t glyphRows(char ch) {
  for (auto& g : FONT) if (g.ch == ch) return g.rows;
  return 0;
}
// Brandt kolom c (0 = links) van rij y (0 = boven)?
inline bool glyphOn(uint32_t rows, int c, int y) {
  if (y < 0 || y >= GLYPH_ROWS || c < 0 || c > 3) return false;
  return (rows >> ((GLYPH_ROWS - 1 - y) * 4)) & (8 >> c);
}
