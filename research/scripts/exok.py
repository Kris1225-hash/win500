import sys
from PIL import Image
def exok(path):
    im=Image.open(path).convert("L")
    W,H=im.size; sx,sy=W/1024,H/640
    # explorer window client area below the address bar (window at ~110..818 x 40..497 in 1024x640)
    reg=im.crop((int(120*sx),int(100*sy),int(800*sx),int(480*sy)))
    h=reg.histogram(); dark=sum(h[:200]); return dark
if __name__=="__main__":
    for p in sys.argv[1:]: print(p, exok(p), "WORKS" if exok(p)>800 else "BLANK")
