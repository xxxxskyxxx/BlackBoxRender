global skyT = dotNetObject "System.Windows.Forms.Timer"
fn skyStep6 = ( skyT.stop(); SkyGIRender.showWindow(); setSaveRequired false; (dotNetClass "System.IO.File").AppendAllText "E:\\SkyGI\\build\\test\\k6.log" "SHOWN\n" )
dotNet.addEventHandler skyT "tick" skyStep6
skyT.interval = 3000
skyT.start()
