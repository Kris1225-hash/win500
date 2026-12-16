from PIL import Image, ImageChops
def pxchanged(a_path,b_path,thr=48):
    a=Image.open(a_path).convert("L").resize((512,320)); b=Image.open(b_path).convert("L").resize((512,320))
    d=ImageChops.difference(a,b)
    d.paste(0,(512-90,320-22,512,320))   # mask taskbar clock
    d.paste(0,(0,14,512,28)); d.paste(0,(0,36,512,47))   # mask background-explorer address-bar strip (repaint ghosting, see w5 explorer bug)
    return sum(d.point(lambda v:255 if v>thr else 0).histogram()[255:])
