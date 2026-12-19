# 시험 스크립트 생성: mkscene.py 이름 장면...   (카메라가 없으면 장면 전체가 보이는 투시 화면에서 렌더)
import sys
body=r'''loadDllsFromDir "E:\\SkyGI\\build\\max\\SkyGI\\" "SkyGI.dlr"
(
  fn p s = ((dotNetClass "System.IO.File").AppendAllText "E:\\SkyGI\\build\\test\\NAME.log" ((s as string)+"\n"))
  local files = #(FILES)
  for k = 1 to files.count do try (
    p ("=== " + files[k]); local ok = loadMaxFile files[k] quiet:true useFileUnits:true
    p ("load " + ok as string + " objects " + objects.count as string + " renderer " + (classof renderers.current) as string)
    for l in lights where (hasProperty l #mesh_source) and l.type == 3 do p ("  mesh light " + l.name + " src " + (l.mesh_source as string))
    renderers.current = SkyGI(); local r = renderers.current; r.maxSamples = 200; r.timeLimit = 60
    local cams = for c in cameras where (superclassof c) == camera and (classof c) != Targetobject collect c
    local nc = amin cams.count 2
    if nc == 0 then ( viewport.setType #view_persp_user; viewport.setTM (inverse (matrix3 [0.75,0.66,0] [-0.28,0.32,0.9] [0.6,-0.68,0.42] [0,0,0])); max zoomext sel all; completeRedraw() )
    for i = 1 to (amax nc 1) do (
      local t0 = timeStamp(); local fo = "E:\\SkyGI\\build\\test\\NAME_" + k as string + "_" + i as string + ".png"
      if nc == 0 then render outputwidth:960 outputheight:600 vfb:off outputfile:fo quiet:true else render camera:cams[i] outputwidth:960 outputheight:600 vfb:off outputfile:fo quiet:true
      p ("render " + i as string + " ms " + (timeStamp()-t0) as string); p (SkyGIRender.log())
    )
  ) catch (p ("ERR " + getCurrentException()); p (try (SkyGIRender.log()) catch ("")))
  p "DONE"
)
'''
name=sys.argv[1]; fs=','.join('@"%s"'%f for f in sys.argv[2:])
open(name+'.ms','w',encoding='utf-8-sig').write(body.replace('NAME',name).replace('FILES',fs))
