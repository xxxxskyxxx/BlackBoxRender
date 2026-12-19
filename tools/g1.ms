global skyT = dotNetObject "System.Windows.Forms.Timer"
global skyN = 0
global skyP, skyStep
fn skyP s = ((dotNetClass "System.IO.File").AppendAllText "E:\\SkyGI\\build\\test\\g1.log" ((s as string)+"\n"))
fn skyS1 = (
  loadMaxFile "E:\\SkyGI\\build\\test\\f1.max" quiet:true useFileUnits:true
  renderers.current = SkyGI()
  renderers.current.maxSamples = 128
  local cs = for c in cameras where (classof c) == Freecamera collect c
  viewport.setCamera cs[1]
  renderSceneDialog.open()
  skyP "READY 1_rendersetup"
)
fn skyS2 = (
  renderSceneDialog.close()
  MatEditor.mode = #basic
  MatEditor.Open()
  local g = getNodeByName "유리"
  setMeditMaterial 1 g.material
  medit.SetActiveMtlSlot 1 true
  skyP "READY 2_material"
)
fn skyS3 = (
  MatEditor.Close()
  local l = SkyGILight pos:[0,-100,200]; l.nodes = #(getNodeByName "유리", getNodeByName "주전자")
  select l
  setCommandPanelTaskMode #modify
  skyP "READY 3_light"
)
fn skyS4 = ( select (getNodeByName "SkyMask001"); skyP "READY 4_mask" )
fn skyS5 = ( local s = for o in objects where (classof o) == SkyGISun collect o; select s[1]; skyP "READY 5_sun" )
fn skyS6 = ( skyP "RENDER"; render vfb:on outputwidth:960 outputheight:600; skyP (SkyGIRender.log()); skyP "READY 6_window" )
fn skyS7 = ( skyT.stop(); skyP "QUIT"; quitMax #noPrompt )
fn skyStep = (
  skyN += 1
  try (
    if skyN == 1 do skyS1()
    if skyN == 3 do skyS2()
    if skyN == 5 do skyS3()
    if skyN == 7 do skyS4()
    if skyN == 9 do skyS5()
    if skyN == 11 do skyS6()
    if skyN == 14 do skyS7()
  ) catch ( skyP ("ERR " + skyN as string + " " + getCurrentException()) )
)
dotNet.addEventHandler skyT "tick" skyStep
skyT.interval = 4000
skyT.start()
skyP "START"
