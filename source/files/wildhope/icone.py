# Dessine l'icône de Wild Hope (éclat de BD + initiales), aucune image du jeu.
import sys, math
from PIL import Image, ImageDraw, ImageFont
S=1024; im=Image.new('RGBA',(S,S)); d=ImageDraw.Draw(im)
INK=(16,12,24,255)
def burst(cx,cy,r1,r2,n,rot,col):
    p=[]
    for i in range(n*2):
        a=rot+i*math.pi/n; r=(r2 if i&1 else r1*(1+.05*math.sin(i*2.4)))
        p.append((cx+math.cos(a)*r,cy+math.sin(a)*r))
    d.polygon(p,fill=col)
burst(530,535,488,372,13,.1,INK); burst(512,512,486,366,13,.1,INK); burst(512,512,452,340,13,.1,(255,214,0,255)); burst(512,512,392,300,13,.1,(232,36,32,255))
f=ImageFont.truetype(sys.argv[1],560)
t=Image.new('RGBA',(S,S)); q=ImageDraw.Draw(t)
for k in range(44,0,-4): q.text((500+k,500+k),'W',font=f,fill=(255,46,136,255),anchor='mm',stroke_width=30,stroke_fill=(255,46,136,255))
q.text((500,500),'W',font=f,fill=INK,anchor='mm',stroke_width=34,stroke_fill=INK)
g=Image.new('RGBA',(S,S)); m=Image.new('L',(S,S)); ImageDraw.Draw(m).text((500,500),'W',font=f,fill=255,anchor='mm')
px=ImageDraw.Draw(g)
for y in range(S):
    k=min(max((y-330)/340,0),1); px.line([(0,y),(S,y)],fill=(255,int(244-184*k),int(80-60*k),255))
t.paste(g,(0,0),m); im.alpha_composite(t.rotate(6,resample=Image.BICUBIC))
im.resize((256,256),Image.LANCZOS).save(sys.argv[2]+'/icon.png')
im.resize((256,256),Image.LANCZOS).save(sys.argv[2]+'/wildhope.ico',sizes=[(16,16),(24,24),(32,32),(48,48),(64,64),(128,128),(256,256)])
