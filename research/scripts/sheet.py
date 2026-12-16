import sys
from PIL import Image, ImageDraw
out=sys.argv[1]; fs=sys.argv[2:]; W=480; H=300; cols=3
rows=(len(fs)+cols-1)//cols; S=Image.new("RGB",(cols*W,rows*(H+18)),(20,20,20)); d=ImageDraw.Draw(S)
for i,f in enumerate(fs):
    im=Image.open(f); im.thumbnail((W,H)); x=(i%cols)*W; y=(i//cols)*(H+18)
    S.paste(im,(x,y+18)); d.text((x+4,y+3),f.split("/")[-1],fill=(255,255,255))
S.save(out)
