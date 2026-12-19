-- Corona / V-Ray / 3ds Max 클래스의 속성 이름과 기본값을 파일로 쓴다
(
 local f = createFile "E:/SkyGI/build/dump/props.txt" encoding:#utf8
 fn dumpClass f n = (
  local c = undefined
  try (c = execute n) catch ()
  if c == undefined then format "## % : 없음\n" n to:f else (
   local o = undefined
   try (o = execute (n + " ()")) catch ( try (o = createInstance c) catch () )
   format "## % id:% super:%\n" n c.classID c.superClassID to:f
   if o == undefined then format "  (만들 수 없음)\n" to:f
   else (
     for p in (getPropNames o) do ( local v = "?"; try (v = getProperty o p) catch (); local s = v as string; if s.count > 70 do s = substring s 1 70; format "  % = %\n" (p as string) s to:f )
     if isValidNode o do ( try (local m = snapshotAsMesh o; format "  mesh:%\n" m.numfaces to:f) catch (format "  mesh 실패\n" to:f); try (delete o) catch () )
   ))
  flush f
 )
 for n in #("CoronaPhysicalMtl","CoronaLegacyMtl","CoronaMtl","CoronaLightMtl","CoronaLayeredMtl","CoronaRaySwitchMtl","CoronaShadowCatcherMtl","CoronaSkinMtl","CoronaHairMtl","CoronaSelectMtl","CoronaVolumeMtl",
  "CoronaBitmap","CoronaColorCorrect","CoronaNormal","CoronaMix","CoronaMultiMap","CoronaRaySwitch","CoronaSky","CoronaTriplanar","CoronaUVWRandomizer","CoronaAO","CoronaColor","CoronaRoundEdges","CoronaBumpConverter","CoronaFrontBack","CoronaDistance","CoronaWire","CoronaData","CoronaOutput","CoronaSelect",
  "CoronaLight","CoronaSun","CoronaProxy","CoronaScatter","ChaosScatter","CoronaCam","CoronaCameraMod","CoronaPattern","CoronaDecal",
  "VRayMtl","VRayLightMtl","VRayBlendMtl","VRay2SidedMtl","VRayOverrideMtl","VRayMtlWrapper","VRayCarPaintMtl","VRayCarPaintMtl2","VRayFastSSS2","VRayBumpMtl","VRaySwitchMtl","VRayALSurfaceMtl","VRayHairNextMtl","VRayFlakesMtl","VRayPluginNodeMtl",
  "VRayBitmap","VRayHDRI","VRayNormalMap","VRayBump2Normal","VRayColor","VRayCompTex","VRayDirt","VRaySky","VRayTriplanarTex","VRayUVWRandomizer","VRayMultiSubTex","VRayEdgesTex","VRayColor2Bump","VRaySoftbox","VRayUserColor","VRayDistanceTex","VRayCurvature","VRayMtlReflect",
  "VRayLight","VRaySun","VRayIES","VRayAmbientLight","VRayProxy","VRayPhysicalCamera","VRayPlane","VRayFur","VRayClipper","VRayEnmesh","VRayDecal","VRaySphere",
  "PhysicalMaterial","StandardMaterial","Blend","CompositeMaterial","Shell_Material","DoubleSided","TopBottom","MultiMaterial","PBRMetalRough","PBRSpecGloss","Raytrace","MatteShadow","Architectural","glTFMaterial","MaterialXMaterial","OpenPBR_Material","Arch___Design__mi","ai_standard_surface",
  "Bitmaptexture","Falloff","Mix","Noise","Color_Correction","CompositeTexturemap","Normal_Bump","OSLMap","MultiTile","Output","RGB_Multiply","Gradient","Gradient_Ramp","Checker","Tiles","Vertex_Color","Physical_Sun___Sky_Environment","RGB_Tint","BaseColor","ColorMap",
  "Free_Light","Target_Light","Omnilight","freeSpot","Targetspot","Directionallight","Skylight","miSkylight","mrAreaOmni","SunPositioner","Physical","Freecamera","RailClone_Pro","Forest_Pro") do ( dumpClass f n )
 close f
 local g = createFile "E:/SkyGI/build/dump/classes.txt" encoding:#utf8
 for s in #(material, textureMap, light, GeometryClass, RendererClass, helper, camera) do ( format "### %\n" s to:g; for c in s.classes do format "% %\n" c (try (c.classID) catch "") to:g )
 close g
)
