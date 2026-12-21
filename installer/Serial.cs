// BLACK BOX RENDER 시리얼 코드. 설치 프로그램(Setup.cs)과 코드 발급기(Keygen.cs)가 함께 쓴다
// 코드는 번호 32비트와 확인 값 68비트를 32진 글자 20개로 적은 것이다. 확인 값은 비밀 키로 만든 HMAC-SHA256의 앞부분이라, 키가 없으면 맞는 코드를 만들 수 없다
using System;
using System.Security.Cryptography;
using System.Text;

public static class Serial {
  const string Abc = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"; // 헷갈리는 I, L, O, U는 쓰지 않는다
  // 사람이 적은 글을 글자만 남겨 정리한다. 줄표와 빈칸은 버리고 O는 0으로, I와 L은 1로 읽는다. 쓸 수 없는 글자가 있으면 빈 글
  public static string Clean(string s) {
    var b = new StringBuilder();
    foreach (char q in (s ?? "").ToUpperInvariant()) {
      char c = q == 'O' ? '0' : q == 'I' || q == 'L' ? '1' : q;
      if (Abc.IndexOf(c) >= 0) b.Append(c); else if (c != '-' && !char.IsWhiteSpace(c)) return "";
    }
    return b.ToString();
  }
  // 다섯 글자씩 줄표로 나눠 보여 준다
  public static string Show(string s) { string c = Clean(s); return c.Length != 20 ? c : c.Substring(0, 5) + "-" + c.Substring(5, 5) + "-" + c.Substring(10, 5) + "-" + c.Substring(15, 5); }
  // 번호 4바이트 + 확인 값 9바이트(끝의 4비트는 쓰지 않는다)
  static byte[] Body(byte[] key, uint id) {
    var m = new byte[] { (byte)'B', (byte)'B', (byte)'R', (byte)'1', (byte)(id >> 24), (byte)(id >> 16), (byte)(id >> 8), (byte)id }; byte[] h;
    using (var a = new HMACSHA256(key)) h = a.ComputeHash(m);
    var r = new byte[13]; Array.Copy(m, 4, r, 0, 4); Array.Copy(h, 0, r, 4, 9); r[12] &= 0xF0; return r;
  }
  public static string Make(byte[] key, uint id) {
    byte[] r = Body(key, id); var b = new StringBuilder();
    for (int i = 0; i < 20; i++) { int v = 0; for (int j = 0; j < 5; j++) { int n = i * 5 + j; v = (v << 1) | ((r[n >> 3] >> (7 - (n & 7))) & 1); } b.Append(Abc[v]); }
    return Show(b.ToString());
  }
  public static bool Check(byte[] key, string s, out uint id) {
    id = 0; string c = Clean(s); if (key == null || key.Length < 16 || c.Length != 20) return false;
    var r = new byte[13];
    for (int i = 0; i < 20; i++) { int v = Abc.IndexOf(c[i]); for (int j = 0; j < 5; j++) if (((v >> (4 - j)) & 1) != 0) { int n = i * 5 + j; r[n >> 3] |= (byte)(0x80 >> (n & 7)); } }
    for (int i = 0; i < 4; i++) id = (id << 8) | r[i];
    byte[] w = Body(key, id); int d = 0; for (int i = 0; i < 13; i++) d |= r[i] ^ w[i]; return d == 0;
  }
  // 키 파일의 글(16진수 64자)을 바이트로. 모양이 다르면 null
  public static byte[] Hex(string s) {
    s = (s ?? "").Trim(); if (s.Length < 32 || s.Length % 2 != 0) return null; var r = new byte[s.Length / 2];
    try { for (int i = 0; i < r.Length; i++) r[i] = Convert.ToByte(s.Substring(i * 2, 2), 16); } catch (FormatException) { return null; }
    return r;
  }
  // 키 지문: 두 곳의 키가 같은지 견줄 때만 쓰는 네 글자
  public static string Mark(byte[] key) { using (var a = SHA256.Create()) return BitConverter.ToString(a.ComputeHash(key), 0, 2).Replace("-", ""); }
}
