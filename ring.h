// Liste en anneau : apres le dernier, le premier. Elle glisse vers le choix au lieu de sauter.
#pragma once
#include <cmath>

struct Ring {
  int size; double place = 1, seen = -99, asked = -99, notches = 0;   // place : ligne au milieu, de 1 a size + 1 exclu ; seen, asked : derniers instants ; notches : reste de molette
  explicit Ring(int n) : size(n) {}
  int wrap(int n) const { return ((n - 1) % size + size) % size + 1; }
  // Bouge de go lignes. Un grand pas s'arrete au bord. Depuis le bord, on passe de l'autre cote, sauf si le defilement
  // n'a pas marque de pause : un elan ou une touche tenue ne fait pas le tour sans le vouloir.
  int step(int from, int go, double now) {
    const bool rested = now - asked > .2; asked = now; const int to = from + go;
    if (to >= 1 && to <= size) return to;
    const int edge = go < 0 ? 1 : size; return from != edge ? edge : rested ? size + 1 - edge : edge;
  }
  // Molette : lines lignes par cran de 120. Les petits pas des paves tactiles s'additionnent.
  int turn(int delta, int lines) { if (delta * notches > 0) notches = 0; notches -= delta * lines / 120.; const int n = (int)notches; notches -= n; return n; }
  // Glisse vers la ligne to par le chemin le plus court. now : horloge en secondes.
  double glide(int to, double now) {
    const double dt = now - seen; seen = now; double d = std::remainder(to - place, (double)size);
    d *= std::exp(-14 * dt); if (dt < 0 || dt > .5 || std::fabs(d) < .02) d = 0;
    place = to - d; if (place < 1) place += size; else if (place >= size + 1) place -= size; return place;
  }
};
