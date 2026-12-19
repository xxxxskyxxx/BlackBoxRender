global skyT = dotNetObject "System.Windows.Forms.Timer"
global skyP, skyTick, skyBusy = false
fn skyP s = ((dotNetClass "System.IO.File").AppendAllText "E:\\SkyGI\\build\\test\\drive.log" ((s as string)+"\n"))
fn skyTick = (
  if not skyBusy and doesFileExist "E:\\SkyGI\\build\\test\\drive.cmd" do (
    skyBusy = true
    local f = "E:\\SkyGI\\build\\test\\drive_run.ms"
    deleteFile f; renameFile "E:\\SkyGI\\build\\test\\drive.cmd" f
    try ( fileIn f quiet:true ) catch ( skyP ("ERR " + getCurrentException()) )
    skyP "DONE"
    skyBusy = false ) )
dotNet.addEventHandler skyT "tick" skyTick
skyT.interval = 300
skyT.start()
try (fileIn "E:\\SkyGI\\tools\\oldnames.ms" quiet:true) catch (skyP (getCurrentException()))
skyP "START"
