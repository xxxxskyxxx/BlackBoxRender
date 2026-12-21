// BLACK BOX RENDER 시리얼 코드 발급기. 이 프로그램과 같은 폴더의 serial.key(비밀 키)로 코드를 만들고, 만든 코드를 issued.csv에 적어 둔다
// 이 폴더(프로그램, serial.key, issued.csv)는 만든 사람만 가진다. 키가 바뀌면 그 전에 보낸 코드는 새 설치 파일에서 맞지 않는다
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using System.Windows.Forms;
[assembly: AssemblyTitle("BLACK BOX RENDER Serial Codes")]
[assembly: AssemblyProduct("BLACK BOX RENDER")]
[assembly: AssemblyCompany("xxxsky")]
[assembly: AssemblyVersion("0.1.0.0")]
[assembly: AssemblyFileVersion("0.1.0.0")]

static class K {
  public static readonly string Dir = Path.GetDirectoryName(Application.ExecutablePath), KeyFile = Path.Combine(Dir, "serial.key"), Log = Path.Combine(Dir, "issued.csv");
  public static byte[] Key; public static bool Fresh; // Fresh: 이번에 키를 새로 만들었다
  static readonly UTF8Encoding Bom = new UTF8Encoding(true);
  // 키를 읽는다. 없으면 새로 만든다. 있는데 읽지 못하면 덮어쓰지 않고 멈춘다
  public static void Load() {
    if (File.Exists(KeyFile)) { Key = Serial.Hex(File.ReadAllText(KeyFile)); if (Key == null) throw new Exception("serial.key 파일을 읽지 못했습니다. 백업해 둔 파일로 바꿔 주세요.\n" + KeyFile); return; }
    var b = new byte[32]; using (var r = new RNGCryptoServiceProvider()) r.GetBytes(b);
    File.WriteAllText(KeyFile, BitConverter.ToString(b).Replace("-", ""), Encoding.ASCII); Key = b; Fresh = true;
  }
  // 발급 기록의 줄: 날짜, 코드, 메모
  public static List<string[]> Rows() {
    var v = new List<string[]>(); if (!File.Exists(Log)) return v; bool first = true;
    foreach (var l in File.ReadAllLines(Log, Encoding.UTF8)) { if (first) { first = false; continue; } string[] c = l.Split(new[] { ',' }, 3); if (c.Length >= 2) v.Add(new[] { c[0], c[1], c.Length > 2 ? c[2].Trim('"').Replace("\"\"", "\"") : "" }); }
    return v;
  }
  // 코드 n개를 만들어 기록에 적는다. 번호는 무작위이고 이미 쓴 번호는 다시 쓰지 않는다
  public static List<string> Make(int n, string memo) {
    var used = new HashSet<string>(); foreach (var r in Rows()) used.Add(Serial.Clean(r[1]));
    var v = new List<string>(); var b = new byte[4]; memo = (memo ?? "").Replace("\r", " ").Replace("\n", " ").Trim();
    using (var g = new RNGCryptoServiceProvider()) while (v.Count < n) { g.GetBytes(b); string c = Serial.Make(Key, BitConverter.ToUInt32(b, 0)); if (used.Add(Serial.Clean(c))) v.Add(c); }
    var s = new StringBuilder(); string day = DateTime.Now.ToString("yyyy-MM-dd HH:mm");
    foreach (var c in v) s.Append(day).Append(',').Append(c).Append(",\"").Append(memo.Replace("\"", "\"\"")).Append("\"\r\n");
    if (!File.Exists(Log)) File.WriteAllText(Log, "날짜,코드,메모\r\n" + s, Bom); else File.AppendAllText(Log, s.ToString(), Encoding.UTF8);
    return v;
  }
  // /init: 키만 준비하고 끝낸다(지문을 mark.txt에 적는다). /make=개수 [/memo=글]: 화면 없이 만들고 끝낸다
  [STAThread] static int Main(string[] a) {
    int make = 0; string memo = ""; bool init = false;
    foreach (var s in a) { if (s == "/init") init = true; if (s.StartsWith("/make=")) int.TryParse(s.Substring(6), out make); if (s.StartsWith("/memo=")) memo = s.Substring(6); }
    Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
    try { Load(); } catch (Exception e) { if (init || make > 0) return 1; MessageBox.Show(e.Message, "BLACK BOX RENDER", MessageBoxButtons.OK, MessageBoxIcon.Warning); return 1; }
    if (init) return 0;
    if (make > 0) { Make(Math.Min(make, 1000), memo); return 0; }
    Application.Run(new KeyWnd()); return 0;
  }
}

class KeyWnd : Form {
  readonly TextBox memo = new TextBox(), outp = new TextBox(), chk = new TextBox(); readonly NumericUpDown num = new NumericUpDown(); readonly Label res = new Label(), foot = new Label();
  float k = 1f; int S(float v) { return (int)Math.Round(v * k); }
  Font F(float pt, string face = "Malgun Gothic") { return new Font(face, pt * k * 96f / 72f, GraphicsUnit.Pixel); }
  Label Lb(string t, int x, int y, int w, int h = 24) { var l = new Label { Text = t, TextAlign = ContentAlignment.MiddleLeft }; l.SetBounds(S(x), S(y), S(w), S(h)); Controls.Add(l); return l; }
  Button Bt(string t, int x, int y, int w, EventHandler f) { var b = new Button { Text = t }; b.SetBounds(S(x), S(y), S(w), S(30)); b.Click += f; Controls.Add(b); return b; }
  public KeyWnd() {
    Text = "BLACK BOX RENDER 시리얼 코드 발급"; SuspendLayout(); AutoScaleMode = AutoScaleMode.None; FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen;
    using (var g = Graphics.FromHwnd(IntPtr.Zero)) k = g.DpiX / 96f; Size wa = Screen.FromPoint(Cursor.Position).WorkingArea.Size, nc = SizeFromClientSize(Size.Empty);
    k = Math.Max(0.75f, Math.Min(k, Math.Min((wa.Width - nc.Width) / 520f, (wa.Height - nc.Height) / 470f))); Font = F(10f); ClientSize = new Size(S(520), S(470));
    try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
    Lb("설치할 때 넣는 시리얼 코드를 만듭니다. 만든 코드는 이 폴더의 issued.csv에 적어 둡니다.", 20, 12, 480, 40);
    Lb("받는 사람 / 메모", 20, 60, 120); memo.SetBounds(S(144), S(60), S(356), S(26));
    Lb("개수", 20, 94, 120); num.SetBounds(S(144), S(94), S(70), S(26)); num.Minimum = 1; num.Maximum = 200; num.Value = 1;
    var go = Bt("코드 만들기", 370, 92, 130, delegate { Make(); }); AcceptButton = go;
    outp.SetBounds(S(20), S(134), S(480), S(150)); outp.Multiline = true; outp.ReadOnly = true; outp.ScrollBars = ScrollBars.Vertical; outp.Font = F(11f, "Consolas"); outp.BackColor = Color.White;
    Bt("코드 복사", 20, 292, 110, delegate { if (outp.Text.Trim() != "") { Clipboard.SetText(outp.Text.Trim()); foot.Text = "코드를 복사했습니다. 메일이나 메신저에 붙여 넣으세요."; } });
    Bt("발급 기록 열기", 138, 292, 130, delegate { if (File.Exists(K.Log)) Process.Start(K.Log); else foot.Text = "아직 만든 코드가 없습니다."; });
    Bt("폴더 열기", 276, 292, 100, delegate { Process.Start(K.Dir); });
    Lb("코드 확인", 20, 344, 120); chk.SetBounds(S(144), S(344), S(356), S(26)); chk.CharacterCasing = CharacterCasing.Upper; chk.Font = F(10.5f, "Consolas"); chk.TextChanged += delegate { Check(); };
    res.SetBounds(S(144), S(374), S(356), S(40)); foot.SetBounds(S(20), S(422), S(480), S(40)); foot.ForeColor = Color.FromArgb(90, 90, 90);
    Controls.AddRange(new Control[] { memo, num, outp, chk, res, foot }); Foot(); if (K.Fresh) foot.Text = "비밀 키(serial.key)를 새로 만들었습니다. 이 폴더를 백업해 두세요. 키가 바뀌면 전에 보낸 코드는 쓸 수 없습니다.";
    ResumeLayout(true);
  }
  void Foot() { foot.Text = "키 지문 " + Serial.Mark(K.Key) + "  ·  지금까지 " + K.Rows().Count + "개 발급  ·  이 폴더는 남에게 주지 마세요."; }
  void Make() {
    try { var v = K.Make((int)num.Value, memo.Text); outp.Text = string.Join("\r\n", v); Foot(); }
    catch (Exception e) { MessageBox.Show(this, "기록 파일에 쓰지 못했습니다. issued.csv가 엑셀에 열려 있으면 닫고 다시 하세요.\n\n" + e.Message, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning); }
  }
  // 받은 사람이 코드가 안 된다고 할 때: 맞는 코드인지, 누구에게 언제 보낸 것인지 본다
  void Check() {
    string c = Serial.Clean(chk.Text); uint id; if (chk.Text.Trim() == "") { res.Text = ""; return; }
    if (!Serial.Check(K.Key, c, out id)) { res.ForeColor = Color.FromArgb(200, 60, 40); res.Text = c.Length < 20 ? "글자가 모자랍니다 (" + c.Length + " / 20)" : "맞지 않는 코드입니다."; return; }
    res.ForeColor = Color.FromArgb(30, 130, 60); res.Text = "맞는 코드입니다. 발급 기록에는 없습니다.";
    foreach (var r in K.Rows()) if (Serial.Clean(r[1]) == c) res.Text = "맞는 코드입니다. " + r[0] + (r[2] != "" ? "  ·  " + r[2] : "");
  }
}
