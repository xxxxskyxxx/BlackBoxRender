#pragma once
HD float tileErrAt(const KScene& S, const KFilm& F, int tx, int ty) {
  float e = 0; int n = 0; for (int y = ty * 8; y < (ty + 1) * 8 && y < S.H; y++) for (int x = tx * 8; x < (tx + 1) * 8 && x < S.W; x++) {
    size_t p = (size_t)y * S.W + x; float c = (float)F.count[p]; if (c < 2) continue; float m = F.stat[p].x / c, v = fmax2(0, F.stat[p].y / c - m * m) * c / (c - 1); e += v / c / ((m + .02f) * (m + .02f)); n++; }
  return n ? sqrtf(e / n) : 0;
}
