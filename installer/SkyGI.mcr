-- BLACK BOX RENDER 명령: Customize > Customize User Interface 의 "BLACK BOX RENDER" 분류에서 메뉴, 툴바, 단축키로 놓을 수 있다
macroScript BlackBox_UseRenderer category:"BLACK BOX RENDER" buttonText:"Use BLACK BOX RENDER" tooltip:"Set BLACK BOX RENDER as the current renderer"
( on execute do ( renderers.current = BLACK_BOX_RENDER(); if not renderers.medit_locked do renderers.medit_locked = true ) )
macroScript BlackBox_Window category:"BLACK BOX RENDER" buttonText:"BLACK BOX RENDER Render Window" tooltip:"Open the BLACK BOX RENDER render window"
( on execute do ( BlackBoxRender.showWindow() ) )
macroScript BlackBox_ConvertScene category:"BLACK BOX RENDER" buttonText:"Convert V-Ray / Corona Scene" tooltip:"Convert all materials, maps, lights, the environment, cameras and proxies of this scene to BLACK BOX RENDER"
( on execute do ( BlackBoxRender.convertScene false true ) )
macroScript BlackBox_ConvertSelected category:"BLACK BOX RENDER" buttonText:"Convert Selected Objects" tooltip:"Convert only the selected objects, lights and cameras to BLACK BOX RENDER"
( on execute do ( BlackBoxRender.convertScene true true ) )
macroScript BlackBox_SaveScene category:"BLACK BOX RENDER" buttonText:"Save BLACK BOX Scene" tooltip:"Save the objects, materials, lights, cameras, render settings and every image file of this scene into one .bbscene file"
( on execute do ( BlackBoxRender.saveScene "" true ) )
macroScript BlackBox_OpenScene category:"BLACK BOX RENDER" buttonText:"Open BLACK BOX Scene" tooltip:"Open a .bbscene file. Its image files are taken out into a folder next to it"
( on execute do ( BlackBoxRender.openScene "" true ) )
macroScript BlackBox_ConvertMaterials category:"BLACK BOX RENDER" buttonText:"Convert Materials" tooltip:"Convert V-Ray and Corona materials to BlackBoxMtl"
( on execute do ( if BlackBoxRender.ask "Converts all V-Ray, Corona and 3ds Max materials in the scene to BlackBoxMtl.\nThe scene also renders without converting. You can undo this with Ctrl+Z." do ( local n = BlackBoxRender.convertMaterials false; BlackBoxRender.say ("Materials: " + n as string + " converted") ) ) )
macroScript BlackBox_ConvertLights category:"BLACK BOX RENDER" buttonText:"Convert Lights" tooltip:"Convert V-Ray and Corona lights to BLACK BOX RENDER lights"
( on execute do ( if BlackBoxRender.ask "Converts all lights in the scene to BlackBoxLight and BlackBoxSun. You can undo this with Ctrl+Z." do ( local n = BlackBoxRender.convertLights(); BlackBoxRender.say ("Lights: " + n as string + " converted") ) ) )
macroScript BlackBox_ConvertProxies category:"BLACK BOX RENDER" buttonText:"Convert Proxies" tooltip:"Save V-Ray and Corona proxies as .bbproxy files that also work without those plugins"
( on execute do ( if BlackBoxRender.ask "Saves every V-Ray and Corona proxy in the scene as a .bbproxy file and puts a BlackBoxProxy in its place. V-Ray proxies need V-Ray on this computer; Corona proxies do not need Corona. The original files are not changed. You can undo this with Ctrl+Z." do (
    local d = BlackBoxRender.proxyFolder(); if d == undefined or d == "" do d = getSavePath caption:(BlackBoxRender.tr "The scene is not saved yet. Choose a folder for the proxy files")
    if d != undefined do BlackBoxRender.say (BlackBoxRender.convertProxies false d + (local l = BlackBoxRender.vrayLeft(); if l == undefined or l == "" then "\n\nThe scene no longer needs V-Ray." else "\n\nStill needs V-Ray: " + l)) ) ) )
macroScript BlackBox_ObjectsToLight category:"BLACK BOX RENDER" buttonText:"Objects to Light" tooltip:"Make the selected objects give off light"
( on isEnabled return (selection.count > 0)
  on execute do ( local a = for o in selection where superClassOf o == GeometryClass and classOf o != BlackBoxClip and classOf o != BlackBoxDecal collect o
    if a.count == 0 then BlackBoxRender.say "Select one or more geometry objects first."
    else undo "Objects to Light" on ( local l = BlackBoxLight pos:selection.center; l.nodes = a; l.shape = 4; select l ) ) )
macroScript BlackBox_ObjectsToClip category:"BLACK BOX RENDER" buttonText:"Objects to Clip" tooltip:"Use the selected closed objects as a BlackBoxClip: they cut everything they touch and are not rendered themselves"
( on isEnabled return (selection.count > 0)
  on execute do ( local a = for o in selection where superClassOf o == GeometryClass and classOf o != BlackBoxClip and classOf o != BlackBoxDecal and classOf o != Targetobject collect o
    if a.count == 0 then BlackBoxRender.say "Select one or more closed geometry objects first."
    else undo "Objects to Clip" on ( local c = BlackBoxClip pos:selection.center; c.shapeNodes = a; max modify mode; select c ) ) )
macroScript BlackBox_AimLights category:"BLACK BOX RENDER" buttonText:"Aim Lights at Object" tooltip:"Select one or more BLACK BOX RENDER lights, run this, then click the object they should point at"
( on isEnabled return (selection.count > 0)
  on execute do ( local a = for o in selection where classOf o == BlackBoxLight or classOf o == BlackBoxSun collect o
    if a.count == 0 then BlackBoxRender.say "Select one or more BLACK BOX RENDER lights first."
    else ( fn okAim o = superClassOf o == GeometryClass and classOf o != Targetobject
      local s = pickObject message:(BlackBoxRender.tr "Click the object to aim at") filter:okAim
      if isValidNode s do undo "Aim Lights" on ( for l in a do BlackBoxRender.aimLightAtObject l s ) ) ) )
macroScript BlackBox_PBRMaterial category:"BLACK BOX RENDER" buttonText:"PBR Material from Files" tooltip:"Pick any one image of a PBR set. BLACK BOX RENDER finds the rest, makes a BlackBoxMtl and assigns it to the selected objects"
( on execute do ( local f = BlackBoxRender.pickImage()
    if f != undefined and f != "" do ( local m = BlackBoxMtl()
      if (BlackBoxRender.loadPBR m f) == 0 then BlackBoxRender.say "No usable image was found."
      else undo "PBR Material" on (
        local a = for o in selection where superClassOf o == GeometryClass collect o
        if a.count > 0 do ( -- UV가 없는 물체가 섞여 있으면 입체 투영으로 바꾼다
          local noUV = false; for o in a do try ( local g = snapshotAsMesh o; if (meshop.getMapSupport g 1) == false or (meshop.getNumMapVerts g 1) == 0 do noUV = true; delete g ) catch ()
          if noUV do ( m.projection = 1; local s = 0; for o in a do ( local d = o.max - o.min; s = amax #(s, d.x, d.y, d.z) ); m.triSize = amax #(s / 2, 0.001) )
          for o in a do o.material = m )
        try ( setMeditMaterial activeMeditSlot m ) catch () ) ) ) )
macroScript BlackBox_AddDirt category:"BLACK BOX RENDER" buttonText:"Add / Remove Dirt" tooltip:"Add corner dirt to the BlackBoxMtl materials of the selected objects. Run it again to remove it"
( on isEnabled return (selection.count > 0)
  on execute do undo "BLACK BOX RENDER Dirt" on ( local d = #(); for o in selection where classOf o.material == BlackBoxMtl do if appendIfUnique d o.material do BlackBoxRender.quickMap o.material 1 ) )
macroScript BlackBox_AddEdgeWear category:"BLACK BOX RENDER" buttonText:"Add / Remove Edge Wear" tooltip:"Add worn edges to the BlackBoxMtl materials of the selected objects. Run it again to remove them"
( on isEnabled return (selection.count > 0)
  on execute do undo "BLACK BOX RENDER Edge Wear" on ( local d = #(); for o in selection where classOf o.material == BlackBoxMtl do if appendIfUnique d o.material do BlackBoxRender.quickMap o.material 2 ) )
macroScript BlackBox_Randomize category:"BLACK BOX RENDER" buttonText:"Randomize per Object On/Off" tooltip:"Shift, turn and slightly recolor the maps for each object, so copies do not look the same. Run it again to turn it off"
( on isEnabled return (selection.count > 0)
  on execute do undo "BLACK BOX RENDER Randomize" on ( local d = #(); for o in selection where classOf o.material == BlackBoxMtl do if appendIfUnique d o.material do ( local m = o.material; if m.varyBy > 0 then m.varyBy = 0 else ( m.varyBy = 1; if m.varyBright == 0 do m.varyBright = 0.1; if m.varyHue == 0 do m.varyHue = 4 ) ) ) )
macroScript BlackBox_CameraFromView category:"BLACK BOX RENDER" buttonText:"BlackBoxCamera from View" tooltip:"Make a BlackBoxCamera that shows the same picture as the current view"
( on execute do ( local c = BlackBoxRender.cameraFromView(); if c != undefined do ( select c; viewport.setCamera c ) ) )
macroScript BlackBox_PlaceDecal category:"BLACK BOX RENDER" buttonText:"Place Decal" tooltip:"Make a decal with the BlackBoxMtl of the selected object, then press Place on Surface and click where to put it"
( on execute do undo "Place Decal" on ( local m = undefined; for o in selection where classOf o.material == BlackBoxMtl while m == undefined do m = o.material
    local p = [0,0,0]; if selection.count > 0 do p = [selection.center.x, selection.center.y, selection.max.z]
    local d = BlackBoxDecal pos:p; if m != undefined do d.decalMtl = m; max modify mode; select d ) )
macroScript BlackBox_ScatterSelected category:"BLACK BOX RENDER" buttonText:"Scatter on Surface" tooltip:"Select the objects to scatter, run this, then click the surface to cover"
( on isEnabled return (selection.count > 0)
  on execute do ( local a = for o in selection where (superClassOf o == GeometryClass or isGroupHead o) and (not isGroupMember o or isOpenGroupMember o) collect o
    if a.count == 0 then BlackBoxRender.say "Select one or more objects to scatter first."
    else ( global skyScatterSkip = a; fn ok o = superClassOf o == GeometryClass and findItem skyScatterSkip o == 0
      local s = pickObject message:(BlackBoxRender.tr "Click the surface to cover") filter:ok
      if isValidNode s do undo "BlackBoxScatter" on ( local k = BlackBoxScatter pos:s.center; k.surfaces = #(s); k.sources = a; select k ) ) ) )
macroScript BlackBox_Guide category:"BLACK BOX RENDER" buttonText:"User Guide (English)" tooltip:"Open the BLACK BOX RENDER user guide"
( on execute do ( shellLaunch ((systemTools.getEnvVariable "ProgramData") + "\\Autodesk\\ApplicationPlugins\\BlackBoxRender\\Contents\\guide.html") "" ) )
macroScript BlackBox_GuideKorean category:"BLACK BOX RENDER" buttonText:"User Guide (Korean)" tooltip:"Open the BLACK BOX RENDER user guide with Korean explanations"
( on execute do ( shellLaunch ((systemTools.getEnvVariable "ProgramData") + "\\Autodesk\\ApplicationPlugins\\BlackBoxRender\\Contents\\guide_ko.html") "" ) )
