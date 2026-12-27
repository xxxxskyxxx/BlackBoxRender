#pragma once
HD float tileErrAt(const KScene& S, const KFilm& F, int tx, int ty) {
  float e = 0, rs = 0; int n = 0, nz = 0; for (int y = ty * 8; y < (ty + 1) * 8 && y < S.H; y++) for (int x = tx * 8; x < (tx + 1) * 8 && x < S.W; x++) {
    size_t p = (size_t)y * S.W + x; float c = (float)F.count[p]; if (c < 2) continue; float m = F.stat[p].x / c, v = fmax2(0, F.stat[p].y / c - m * m) * c / (c - 1); e += v / c / ((m + .02f) * (m + .02f)); n++; if (m > 1e-12f) { nz++; rs += fmin2(1.f, v / c / (m * m)); } /* 아주 작은 값은 제곱하면 0이 되어 0을 0으로 나누게 된다. 그러면 오차가 숫자가 아니게 되어 렌더가 28표본에서 끝났다. 그런 화소는 빛을 못 받은 것으로 센다 */ }
  if (!n) return 0; e /= n;
  // 빛이 드물게만 닿는 곳(창에서 먼 방): 아직 한 번도 빛을 받지 못한 화소가 섞여 있고, 받은 화소도 한두 번뿐이라 제 값조차 믿을 수 없다. 위 식은 그런 타일을 "어두워서 다 됐다"고 보아 12표본에서 렌더가 끝났다
  // 받은 화소의 상대 오차(r, 한 번 받았으면 1)가 클 때만 못 받은 화소의 비율만큼 오차를 더한다. 검은 배경에 걸친 물체처럼 받은 화소가 충분히 계산된 타일은 r이 작아 그대로다
  if (nz > 0 && nz < n) { float r = rs / nz, k = (r - .05f) / .45f; k = k < 0 ? 0 : k > 1 ? 1 : k; e += (1 - nz / (float)n) * k * k * (3 - 2 * k); }
  return sqrtf(e);
}
// 조명 믹스를 바꿨을 때: 조명별 합계(믹스를 곱하지 않은 값)로 최종 합계를 다시 만든다. 노이즈 통계는 상대 오차가 같다고 보고 새 밝기에 맞춘다. 슈퍼샘플이 아닐 때만 쓴다
HD void regainAt(const KScene& S, const KFilm& F, uint32_t p) {
  v3 t = V(0); for (int g = 0; g < F.nLg; g++) { const float* l = F.lg + ((size_t)F.lgN * g + p) * 3; t += lgGain(S, g, V(l[0], l[1], l[2])); } F.beauty[p].x = t.x; F.beauty[p].y = t.y; F.beauty[p].z = t.z; float c = (float)F.count[p]; if (c < 1) return;
  float m = F.stat[p].x / c, r = m > 1e-12f ? fmax2(0, F.stat[p].y / c - m * m) / (m * m) : 1.f, l = lum(t) / c * S.cam.exposureMul; l = l / (1 + l); F.stat[p].x = l * c; F.stat[p].y = l * l * (1 + r) * c; }
