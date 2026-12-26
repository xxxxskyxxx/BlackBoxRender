// BLACK BOX RENDER 설치·제거 프로그램. 관리자 권한 없이 C:\ProgramData\Autodesk\ApplicationPlugins\BlackBoxRender 에 설치한다
using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.Drawing;
using System.IO;
using System.IO.Compression;
using System.Reflection;
using System.Runtime.InteropServices;
using System.Threading;
using System.Windows.Forms;
using Microsoft.Win32;
[assembly: AssemblyTitle("BLACK BOX RENDER Setup")]
[assembly: AssemblyProduct("BLACK BOX RENDER")]
[assembly: AssemblyCompany("xxxsky")]
[assembly: AssemblyCopyright("© 2026 xxxsky. All rights reserved.")]
[assembly: AssemblyVersion("0.4.2.0")]
[assembly: AssemblyFileVersion("0.4.2.0")]

static class P {
  const string Un = @"Software\Microsoft\Windows\CurrentVersion\Uninstall\";
#if TEST // 시험본은 실제 설치 폴더와 제거 목록을 건드리지 않는다
  const string Key = Un + "BlackBoxRenderTest", OldKey = Un + "SkyGITest", Lic = @"Software\BlackBoxRenderTest"; static readonly string Root = Path.GetFullPath(Environment.GetEnvironmentVariable("BBR_TEST_ROOT"));
#else
  const string Key = Un + "BlackBoxRender", OldKey = Un + "SkyGI", Lic = @"Software\BlackBoxRender"; static readonly string Root = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.CommonApplicationData), @"Autodesk\ApplicationPlugins");
#endif
  static readonly string Dir = Path.Combine(Root, "BlackBoxRender"), Old = Path.Combine(Root, "SkyGI"); // Old: 이름을 바꾸기 전의 설치 폴더. 같은 플러그인이 두 번 올라가지 않게 지운다
  const string Exe = @"Contents\engine\BlackBoxRender.exe";

  // 시리얼 코드. 설치 파일을 만들 때 넣은 비밀 키(serial.key)로 맞는지 본다. 키를 넣지 않고 만든 설치 파일은 코드를 묻지 않는다
  public static readonly byte[] SKey = LoadKey(); public static string Code = "";
  static byte[] LoadKey() { using (var s = Assembly.GetExecutingAssembly().GetManifestResourceStream("serial.key")) { if (s == null) return null; using (var r = new StreamReader(s)) return Serial.Hex(r.ReadToEnd()) ?? new byte[0]; } } /* 키가 깨졌으면 어떤 코드도 맞지 않게 한다 */
  public static bool CodeOk(string c) { uint id; return SKey == null || Serial.Check(SKey, c, out id); }
  // 이 컴퓨터에서 전에 통과한 코드. 업데이트하거나 다시 설치할 때 다시 묻지 않는다
  static string Saved() { try { using (var k = Registry.CurrentUser.OpenSubKey(Lic)) { string v = k == null ? null : k.GetValue("Serial") as string; return v != null && CodeOk(v) ? v : ""; } } catch { return ""; } }

  public static bool Ko = true; // 화면 글은 한글이 먼저다. 화면 가운데의 단추로 영어로 바꾼다
  public static string L(string en, string ko) { return Ko ? ko : en; }
  [STAThread] static int Main(string[] a) {
    bool un = false, quiet = false;
    foreach (var s in a) { if (s == "/uninstall") un = true; if (s == "/S") quiet = true; if (s.StartsWith("/serial=", StringComparison.OrdinalIgnoreCase)) Code = s.Substring(8); }
    if (Code == "" && SKey != null) Code = Saved();
    if (un) { // 설치 폴더의 자기 자신도 지울 수 있게 임시 폴더로 옮겨 실행한다
      string me = Application.ExecutablePath;
      if (me.StartsWith(Dir, StringComparison.OrdinalIgnoreCase)) {
        string t = Path.Combine(Path.GetTempPath(), "BlackBoxRender_Uninstall.exe"); File.Copy(me, t, true);
        Process.Start(new ProcessStartInfo(t, "/uninstall" + (quiet ? " /S" : "")) { UseShellExecute = false, WorkingDirectory = Path.GetTempPath() });
        return 0;
      }
      Thread.Sleep(700); // 원본 프로그램이 끝나기를 기다린다
    }
    if (quiet) {
      try { string b = Busy(); if (b != null) throw new Exception(b); if (un) Remove(null); else Install(null); return 0; }
      catch (Exception e) { File.WriteAllText(Path.Combine(Path.GetTempPath(), "BlackBoxRender_setup_error.txt"), e.ToString()); return 1; }
    }
    Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false); Application.Run(new Wnd(un)); return 0;
  }

  // 이 컴퓨터에 실제로 설치된 3ds Max(2023~2027). 레지스트리 번호는 25.0이 2023이다. 제거한 뒤 남은 기록은 실행 파일이 없으면 세지 않는다
  static int[] found;
  public static int[] Found { get {
    if (found != null) return found; var v = new List<int>();
    using (var b = RegistryKey.OpenBaseKey(RegistryHive.LocalMachine, RegistryView.Registry64))
      for (int y = 2023; y <= 2027; y++) {
        var at = new List<string> { Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFiles), @"Autodesk\3ds Max " + y), Environment.GetEnvironmentVariable("ADSK_3DSMAX_x64_" + y) };
        using (var k = b.OpenSubKey(@"SOFTWARE\Autodesk\3dsMax\" + (y - 1998) + ".0")) if (k != null) at.Add(k.GetValue("Installdir") as string);
        foreach (var d in at) { try { if (!string.IsNullOrEmpty(d) && File.Exists(Path.Combine(d.Trim().Trim('"'), "3dsmax.exe"))) { v.Add(y); break; } } catch (ArgumentException) { } }
      }
    return found = v.ToArray(); } }
  public static bool HasMax { get { return Found.Length > 0; } }
  public static string Names { get { return "3ds Max " + string.Join(", ", Array.ConvertAll(Found, y => y.ToString())); } }

  // 설치된 파일을 쓰고 있으면 바꿀 수 없다
  public static string Busy() {
    var all = new List<string> { Path.Combine(Dir, Exe), Path.Combine(Old, @"Contents\SkyGI.dlr"), Path.Combine(Old, @"Contents\engine\SkyGI.exe") };
    for (int y = 2023; y <= 2027; y++) { all.Add(Path.Combine(Dir, @"Contents\" + y + @"\BlackBoxRender.dlr")); all.Add(Path.Combine(Old, @"Contents\" + y + @"\SkyGI.dlr")); }
    foreach (var p in all) {
      if (!File.Exists(p)) continue;
      try { using (File.Open(p, FileMode.Open, FileAccess.ReadWrite, FileShare.None)) { } }
      catch (IOException) { return P.L("The renderer is in use. Save your work, close 3ds Max and the render window, then try again.", "렌더러를 쓰고 있습니다. 작업을 저장하고 3ds Max와 렌더 창을 닫은 뒤 다시 하세요."); }
    }
    return null;
  }

  // 설치 목록에 적힌 파일만 지우고, 비게 된 폴더를 정리한다
  static void Wipe(string dir, params string[] extra) {
    string list = Path.Combine(dir, "installed.txt"), root = Path.GetFullPath(dir) + "\\"; if (!Directory.Exists(dir)) return; var dirs = new HashSet<string>(StringComparer.OrdinalIgnoreCase);
    var all = new List<string>(extra); if (File.Exists(list)) all.AddRange(File.ReadAllLines(list));
    foreach (var l in all) {
      if (l.Trim() == "") continue;
      string p = Path.GetFullPath(Path.Combine(dir, l)); if (!p.StartsWith(root, StringComparison.OrdinalIgnoreCase)) continue;
      if (File.Exists(p)) File.Delete(p);
      for (string d = Path.GetDirectoryName(p); d.Length >= root.Length - 1; d = Path.GetDirectoryName(d)) dirs.Add(d);
    }
    if (File.Exists(list)) File.Delete(list);
    var order = new List<string>(dirs); order.Sort((x, y) => y.Length - x.Length);
    foreach (var d in order) if (Directory.Exists(d) && Directory.GetFileSystemEntries(d).Length == 0) Directory.Delete(d);
  }
  // 옛 이름(SkyGI)으로 설치된 것을 지운다. 설정은 새 이름의 렌더러가 처음 켜질 때 옮겨 온다
  static void WipeOld() {
    var x = new List<string> { "PackageContents.xml" }; for (int y = 2023; y <= 2027; y++) x.Add(@"Contents\" + y + @"\SkyGI.dlr");
    Wipe(Old, x.ToArray()); Registry.CurrentUser.DeleteSubKeyTree(OldKey, false);
    // 3ds Max가 사용자 폴더에 복사해 둔 옛 명령(SkyGI-*.mcr). 남으면 눌러도 되지 않는 단추가 된다
#if TEST
    string m = Path.Combine(Root, "3dsMax");
#else
    string m = Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData), @"Autodesk\3dsMax");
#endif
    if (Directory.Exists(m)) foreach (var v in Directory.GetDirectories(m, "20?? - 64bit")) foreach (var l in Directory.GetDirectories(v)) { string u = Path.Combine(l, "usermacros"); if (Directory.Exists(u)) foreach (var f in Directory.GetFiles(u, "SkyGI-Sky*.mcr")) try { File.Delete(f); } catch { } }
  }

  public static void Install(Action<int, string> tell) {
    if (!CodeOk(Code)) throw new Exception(P.L("The serial code is not valid.", "시리얼 코드가 맞지 않습니다."));
    if (!HasMax) throw new Exception(P.L("3ds Max was not found. BLACK BOX RENDER requires 3ds Max 2023, 2024, 2025, 2026 or 2027.", "3ds Max를 찾지 못했습니다. BLACK BOX RENDER에는 3ds Max 2023~2027이 필요합니다."));
    WipeOld(); Wipe(Dir); Directory.CreateDirectory(Dir); string root = Path.GetFullPath(Dir) + "\\"; long size = 0;
    using (var st = Assembly.GetExecutingAssembly().GetManifestResourceStream("payload.zip")) using (var z = new ZipArchive(st, ZipArchiveMode.Read)) {
      var names = new List<string>(); foreach (var e in z.Entries) if (e.Name != "") names.Add(e.FullName.Replace('/', '\\'));
      names.Add("Uninstall.exe"); File.WriteAllLines(Path.Combine(Dir, "installed.txt"), names); int i = 0;
      foreach (var e in z.Entries) {
        if (e.Name == "") continue;
        string p = Path.GetFullPath(Path.Combine(Dir, e.FullName)); if (!p.StartsWith(root, StringComparison.OrdinalIgnoreCase)) continue;
        if (tell != null) tell(5 + 65 * i++ / z.Entries.Count, e.Name + P.L(" copying", " 복사 중"));
        Directory.CreateDirectory(Path.GetDirectoryName(p)); e.ExtractToFile(p, true); size += e.Length;
      }
    }
    string un = Path.Combine(Dir, "Uninstall.exe"); File.Copy(Application.ExecutablePath, un, true);
    using (var k = Registry.CurrentUser.CreateSubKey(Key)) {
      k.SetValue("DisplayName", "BLACK BOX RENDER (renderer for 3ds Max)"); k.SetValue("DisplayVersion", "0.4.2"); k.SetValue("Publisher", "xxxsky"); k.SetValue("URLInfoAbout", "https://github.com/xxxxskyxxx/BlackBoxRender"); k.SetValue("InstallLocation", Dir);
      k.SetValue("DisplayIcon", Path.Combine(Dir, Exe)); k.SetValue("UninstallString", "\"" + un + "\" /uninstall"); k.SetValue("QuietUninstallString", "\"" + un + "\" /uninstall /S");
      k.SetValue("EstimatedSize", (int)(size / 1024), RegistryValueKind.DWord); k.SetValue("NoModify", 1, RegistryValueKind.DWord); k.SetValue("NoRepair", 1, RegistryValueKind.DWord);
    }
    if (SKey != null) try { using (var k = Registry.CurrentUser.CreateSubKey(Lic)) k.SetValue("Serial", Serial.Show(Code)); } catch { }
    if (tell != null) tell(75, P.L("Preparing for your graphics card (about a minute the first time)", "그래픽카드에 맞게 준비하는 중 (처음 한 번, 1분쯤)"));
    try { var q = Process.Start(new ProcessStartInfo(Path.Combine(Dir, Exe), "--warm") { UseShellExecute = false }); if (!q.WaitForExit(240000)) q.Kill(); } catch { } // 실패해도 첫 렌더 때 준비한다
    if (tell != null) tell(100, P.L("Installation complete", "설치했습니다"));
  }

  public static void Remove(Action<int, string> tell) {
    if (tell != null) tell(30, P.L("Removing files", "파일을 지우는 중"));
    WipeOld(); Wipe(Dir); Registry.CurrentUser.DeleteSubKeyTree(Key, false);
    if (tell != null) tell(100, P.L("Uninstall complete", "제거했습니다"));
  }
}

class Wnd : Form {
  readonly bool un; readonly Button go = new Button(), no = new Button(), lg = new Button(); readonly ProgressBar bar = new ProgressBar(); readonly Label info = new Label(), st = new Label(), sl = new Label(), sh = new Label(); readonly TextBox box = new TextBox(); bool done, busy, failed;
  readonly bool ask; int dy; /* ask: 시리얼 코드를 묻는 설치 화면. 그때는 코드 줄만큼(dy) 창이 길어지고 아래 것들이 내려간다 */
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] static extern IntPtr SendMessage(IntPtr h, int m, IntPtr w, string l);
  static readonly Color Bg = Color.FromArgb(25, 27, 31), Fg = Color.FromArgb(232, 234, 238), Gr = Color.FromArgb(255, 176, 84);
  float k = 1f; /* 화면 배율. 100%가 1이고, 창이 화면에 다 들어가지 않으면 그만큼 줄인다 */
  int S(float v) { return (int)Math.Round(v * k); }
  Font F(float pt, string face = "Malgun Gothic") { return new Font(face, pt * k * 96f / 72f, GraphicsUnit.Pixel); }
  public Wnd(bool u) {
    un = u; ask = !un && P.SKey != null; dy = ask ? 38 : 0; Text = un ? "BLACK BOX RENDER Uninstall" : "BLACK BOX RENDER Setup"; SuspendLayout(); AutoScaleMode = AutoScaleMode.None; /* 자리와 크기, 글자 크기에 배율을 직접 곱한다. WinForms의 자동 배율은 150%에서 글 상자만 두 번 키워 진행 글과 단추를 덮었다 */
    DoubleBuffered = true; BackColor = Bg; ForeColor = Fg; FormBorderStyle = FormBorderStyle.FixedDialog; MaximizeBox = false; StartPosition = FormStartPosition.CenterScreen;
    using (var g = Graphics.FromHwnd(IntPtr.Zero)) k = g.DpiX / 96f; Size wa = Screen.FromPoint(Cursor.Position).WorkingArea.Size, nc = SizeFromClientSize(Size.Empty);
#if TEST // 시험: 배율과 화면 크기를 정해 주고, 끝난 화면이나 실패한 화면을 바로 띄운다
    string ts = Environment.GetEnvironmentVariable("BBR_TEST_SCALE"), tw = Environment.GetEnvironmentVariable("BBR_TEST_WORK"), tt = Environment.GetEnvironmentVariable("BBR_TEST_STATE");
    if (!string.IsNullOrEmpty(ts)) k = float.Parse(ts, System.Globalization.CultureInfo.InvariantCulture); if (!string.IsNullOrEmpty(tw)) wa = new Size(int.Parse(tw.Split('x')[0]), int.Parse(tw.Split('x')[1])); done = tt == "done"; failed = tt == "fail";
#endif
    k = Math.Max(0.75f, Math.Min(k, Math.Min((wa.Width - nc.Width) / 600f, (wa.Height - nc.Height) / (487f + dy)))); Font = F(10f); ClientSize = new Size(S(600), S(487 + dy));
    try { Icon = Icon.ExtractAssociatedIcon(Application.ExecutablePath); } catch { }
    try { using (var q = Assembly.GetExecutingAssembly().GetManifestResourceStream("banner.jpg")) using (var b = Image.FromStream(q)) art = new Bitmap(b); } catch { }
    info.SetBounds(S(28), S(268), S(544), S(122)); /* 영어는 여섯 줄이 된다 */
    st.SetBounds(S(28), S(393 + dy), S(544), S(22)); st.ForeColor = Color.FromArgb(165, 170, 180); bar.SetBounds(S(31), S(419 + dy), S(538), S(6)); bar.Visible = false;
    /* 시리얼 코드 줄: 이름, 입력 칸, 맞는지 알리는 글 */
    box.Font = F(10.5f, "Consolas"); box.BackColor = Color.FromArgb(38, 41, 47); box.ForeColor = Fg; box.BorderStyle = BorderStyle.FixedSingle; box.CharacterCasing = CharacterCasing.Upper; box.MaxLength = 40; box.SetBounds(S(124), S(394), S(236), box.PreferredHeight);
    sl.SetBounds(S(28), box.Top, S(94), box.Height); sl.TextAlign = ContentAlignment.MiddleLeft; sh.SetBounds(S(370), box.Top, S(202), box.Height); sh.TextAlign = ContentAlignment.MiddleLeft; sh.Font = F(9f);
    box.HandleCreated += delegate { SendMessage(box.Handle, 0x1501, (IntPtr)1, "XXXXX-XXXXX-XXXXX-XXXXX"); }; box.Text = P.CodeOk(P.Code) ? Serial.Show(P.Code) : P.Code; box.TextChanged += delegate { Ready(); }; sl.Visible = sh.Visible = box.Visible = ask && !done;
    Btn(go, "", 363, Gr, Color.FromArgb(28, 18, 6)); Btn(no, "", 471, Color.FromArgb(52, 56, 64), Fg); AcceptButton = go; CancelButton = no;
    Btn(lg, "", 484, Color.FromArgb(38, 41, 47), Fg); lg.SetBounds(S(484), S(221), S(88), S(26)); lg.Font = F(9f); lg.TabStop = false; if (done) { no.Visible = false; go.Left = no.Left; } /* 언어 단추: 그림 아래쪽, 화면 가운데 높이 */
    no.Click += delegate { Close(); }; go.Click += delegate { Go(); }; lg.Click += delegate { P.Ko = !P.Ko; Texts(); }; Texts();
    Controls.AddRange(new Control[] { info, sl, box, sh, st, bar, go, no, lg }); if (ask && !done) { ActiveControl = box; box.SelectionStart = box.TextLength; } FormClosing += (s, e) => { if (busy) e.Cancel = true; }; ResumeLayout(true);
  }
  Bitmap art;
  // 코드가 맞을 때만 설치 단추를 켠다. 맞는지는 입력 칸 옆에 바로 알린다
  void Ready() {
    string c = Serial.Clean(box.Text); bool ok = !ask || P.CodeOk(box.Text), full = c.Length >= 20 || (c == "" && box.Text.Trim() != "");
    if (ask) { sh.ForeColor = ok ? Color.FromArgb(120, 210, 140) : full ? Color.FromArgb(255, 128, 104) : Color.FromArgb(165, 170, 180); sh.Text = ok ? P.L("Code accepted.", "맞는 코드입니다.") : full ? P.L("This code is not valid.", "코드가 맞지 않습니다.") : P.L("Enter your serial code.", "코드를 넣어 주세요."); }
    go.Enabled = !busy && (done || un || (P.HasMax && ok)); go.BackColor = go.Enabled || busy ? Gr : Color.FromArgb(84, 68, 50); /* 누를 수 없을 때는 어둡게 */
  }
  // 지금 단계(처음, 끝남, 실패)의 글을 고른 언어로 적는다. 언어 단추를 누를 때마다 다시 부른다
  void Texts() {
    lg.Text = P.Ko ? "English" : "한국어"; no.Text = P.L("Cancel", "취소"); go.Text = done ? P.L("Close", "닫기") : un ? P.L("Uninstall", "제거") : P.L("Install", "설치"); sl.Text = P.L("Serial code", "시리얼 코드"); Ready();
    if (done) { st.Text = un ? P.L("Uninstall complete", "제거했습니다") : P.L("Installation complete", "설치했습니다");
      info.Text = un ? P.L("BLACK BOX RENDER has been removed.", "BLACK BOX RENDER를 제거했습니다.") : P.L("Installed for " + P.Names + ".\n\nOpen 3ds Max and choose BLACK BOX RENDER under Render Setup (F10) > Renderer. The user guide is in the Settings tab of the BLACK BOX RENDER render window, in English and Korean.", P.Names + "에 설치했습니다.\n\n3ds Max의 Render Setup(F10) > Renderer에서 BLACK BOX RENDER를 고르세요.\n사용 설명서는 BLACK BOX RENDER 렌더 창의 설정 탭에 있습니다."); Fit(); return; }
    if (failed) st.Text = P.L("Could not finish", "끝내지 못했습니다");
    info.Text = un ? P.L("Removes BLACK BOX RENDER from every version of 3ds Max on this computer.\n\nScene files, rendered images and saved presets are kept.\nPlease close 3ds Max first.", "이 컴퓨터의 모든 3ds Max에서 BLACK BOX RENDER를 제거합니다.\n\n장면 파일, 렌더한 이미지, 저장한 프리셋은 남습니다.\n먼저 3ds Max를 닫아 주세요.")
      : (P.HasMax ? P.L("Found on this computer:  ", "이 컴퓨터에 있는 버전:  ") + P.Names + (P.Found.Length > 1 ? P.L("\nBLACK BOX RENDER will be installed for all of them at once.", "\n모든 버전에 한꺼번에 설치합니다.") : P.L("\nBLACK BOX RENDER will be installed for it.", "\n이 버전에 설치합니다.")) : P.L("3ds Max 2023 - 2027 was not found on this computer.", "이 컴퓨터에서 3ds Max 2023~2027을 찾지 못했습니다.")) + P.L("\n\nIncludes the renderer, material, smart maps, lights, cameras, scatter, proxies and render window.\nPlease close 3ds Max first. Administrator rights are not needed.", "\n\n렌더러, 재질, 스마트 맵, 조명, 카메라, 스캐터, 프록시, 렌더 창이 들어 있습니다.\n먼저 3ds Max를 닫아 주세요. 관리자 권한은 필요 없습니다."); Fit();
  }
  // 글이 상자보다 길면 글자를 조금 줄인다. 배율마다 줄이 바뀌는 자리가 달라서 한 줄이 더 생기기도 한다
  void Fit() { for (float pt = 10f; ; pt -= 0.5f) { var f = F(pt); if (pt <= 8f || TextRenderer.MeasureText(info.Text, f, new Size(info.Width - S(8), 0), TextFormatFlags.WordBreak | TextFormatFlags.TextBoxControl).Height <= info.Height) { info.Font = f; return; } f.Dispose(); } }
  // 위쪽 그림과 제목
  protected override void OnPaint(PaintEventArgs e) {
    base.OnPaint(e); var g = e.Graphics; int w = ClientSize.Width, h = w * 514 / 1200; float k = w / 600f;
    if (art != null) { g.InterpolationMode = System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic; g.PixelOffsetMode = System.Drawing.Drawing2D.PixelOffsetMode.HighQuality; g.DrawImage(art, new Rectangle(0, 0, w, h)); }
    g.TextRenderingHint = System.Drawing.Text.TextRenderingHint.AntiAliasGridFit; using (var f = new Font("Segoe UI Semibold", 30f * k, GraphicsUnit.Pixel)) using (var v = new Font("Segoe UI", 13f * k, GraphicsUnit.Pixel)) { g.DrawString("BLACK BOX RENDER", f, Brushes.White, 24 * k, 22 * k); var av = System.Reflection.Assembly.GetExecutingAssembly().GetName().Version; g.DrawString("Version " + av.Major + "." + av.Minor + (av.Build > 0 ? "." + av.Build : "") + " for 3ds Max 2023 - 2027", v, Brushes.White, 27 * k, 64 * k); }
  }
  void Btn(Button b, string t, int x, Color bg, Color fg) { b.Text = t; b.SetBounds(S(x), S(437 + dy), S(98), S(36)); b.FlatStyle = FlatStyle.Flat; b.FlatAppearance.BorderSize = 0; b.BackColor = bg; b.ForeColor = fg; }
  void Tell(int p, string s) { BeginInvoke((Action)(() => { bar.Value = p; st.Text = s; })); }
  void Go() {
    if (done) { Close(); return; }
    string b = P.Busy(); if (b != null) { MessageBox.Show(this, b, Text, MessageBoxButtons.OK, MessageBoxIcon.Information); return; }
    if (ask) { if (!P.CodeOk(box.Text)) { Ready(); return; } P.Code = box.Text; }
    busy = true; failed = false; go.Enabled = no.Enabled = lg.Enabled = box.Enabled = false; bar.Visible = true;
    new Thread(() => {
      string er = null; try { if (un) P.Remove(Tell); else P.Install(Tell); } catch (Exception e) { er = e.Message; }
      BeginInvoke((Action)(() => {
        busy = false; lg.Enabled = true;
        if (er != null) { no.Enabled = box.Enabled = true; failed = true; bar.Visible = false; Texts(); MessageBox.Show(this, er, Text, MessageBoxButtons.OK, MessageBoxIcon.Warning); return; }
        done = true; no.Visible = sl.Visible = sh.Visible = box.Visible = false; go.Left = no.Left; Texts();
      }));
    }) { IsBackground = true }.Start();
  }
}
