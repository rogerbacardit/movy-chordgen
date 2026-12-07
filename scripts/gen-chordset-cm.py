# Genera layout-chordset-pop-cm.png: chordset pop en raiz C, escala menor natural (Cm).
# Reutiliza gen-docs-images.py cambiando escala/nombres; el resto de imagenes van a una carpeta que se borra.
import os,shutil
H=os.path.dirname(os.path.abspath(__file__)); IMG=os.path.join(H,"..","docs","img")
src=open(os.path.join(H,"gen-docs-images.py")).read()
src=src.replace('OUT=os.path.join(os.path.dirname(os.path.abspath(__file__)),"..","docs","img")+os.sep','OUT=%r+os.sep'%os.path.join(IMG,"_cm"))
src=src.replace('NOTES12=["C","C#","D","D#","E","F","F#","G","G#","A","A#","B"]','NOTES12=["C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B"]')
src=src.replace("SCM=[0,2,4,5,7,9,11]","SCM=[0,2,3,5,7,8,10]")
src=src.replace("Shown for root C, scale major.","Shown for root C, scale minor (Cm).")
src=src.replace('bank pop (v0.16)','bank pop, Cm').replace('"ChordGen on the Ableton Move - layout \\"chordset\\", %s (v0.16)"','"ChordGen on the Ableton Move - layout \\"chordset\\", %s, Cm"')
os.makedirs(os.path.join(IMG,"_cm"),exist_ok=True)
exec(compile(src,"gen","exec"),{"__file__":os.path.join(H,"gen-docs-images.py")})
shutil.move(os.path.join(IMG,"_cm","layout-chordset-pop.png"),os.path.join(IMG,"layout-chordset-pop-cm.png"))
shutil.rmtree(os.path.join(IMG,"_cm"))
