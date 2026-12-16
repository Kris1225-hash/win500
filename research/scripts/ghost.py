import sys
from PIL import Image
def ghost(p):
    im=Image.open(p).convert("L"); W,H=im.size; sx,sy=W/1024,H/640
    reg=im.crop((int(260*sx),int(72*sy),int(770*sx),int(88*sy)))
    return sum(reg.histogram()[:160])
if __name__=="__main__":
    for p in sys.argv[1:]: print(p,ghost(p))
