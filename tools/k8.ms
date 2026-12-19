global skyT = dotNetObject "System.Windows.Forms.Timer"
global skyN = 0
global skyStep
fn skyP s = ((dotNetClass "System.IO.File").AppendAllText "E:\\SkyGI\\build\\test\\k8.log" ((s as string)+"\n"))
fn skyS = ( skyP ("  live " + (SkyGIRender.isRealtime()) as string + " size " + renderWidth as string + "x" + renderHeight as string) )
fn skyStep = ( skyN += 1; skyT.stop()
  try (
    if skyN == 1 do ( resetMaxFile #noprompt; delete objects; units.SystemType = #centimeters; renderers.current = SkyGI(); plane width:600 length:600; teapot radius:40 wirecolor:orange; SkyGILight pos:[0,0,250]; viewport.setLayout #layout_1; viewport.setType #view_persp_user; renderers.current.timeLimit = 4; renderWidth = 1280; renderHeight = 720; renderSceneDialog.open(); max quick render )
    if skyN == 2 do skyP "GO"
    if skyN > 2 do skyS()
    if skyN == 14 do ( skyP "BUSY"; sleep 6; skyP "BUSYEND" )
    if skyN == 18 do ( skyP (SkyGIRender.log()); skyP "QUIT"; setSaveRequired false; quitMax #noPrompt )
  ) catch ( skyP ("ERR " + skyN as string + " " + getCurrentException()) ); if skyN < 18 do skyT.start() )
dotNet.addEventHandler skyT "tick" skyStep
skyT.interval = 1800
skyT.start()
