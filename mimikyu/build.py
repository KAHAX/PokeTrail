"""Run in Blender background mode. Builds a rigid-joint rig and portable model."""
import bpy as b, os, struct, zlib, runpy
from pathlib import Path
from math import *
from mathutils import Vector,Matrix,Euler
os.chdir(Path(__file__).resolve().parent.parent)
b.ops.wm.read_factory_settings(use_empty=True)
s=b.context.scene
colors=[0xe3d9ba,0x282727,0x0b0906,0xad601e,0x674f40,0x31251e,0x513e32,0xada083]
mats=[]
for c,n in zip(colors,['Linen','Charcoal','Ink','Ochre','Wood','Bark','End grain','Linen shadow']):
 m=b.data.materials.new(n);m.diffuse_color=[((c>>j&255)/255)**2.2 for j in (16,8,0)]+[1];m.use_nodes=True;m.node_tree.nodes.get('Principled BSDF').inputs['Base Color'].default_value=m.diffuse_color;m.node_tree.nodes.get('Principled BSDF').inputs['Roughness'].default_value=.88;m.node_tree.nodes.get('Principled BSDF').inputs['Specular IOR Level'].default_value=.12;mats.append(m)
tree=mats[0].node_tree
attr=tree.nodes.new('ShaderNodeAttribute');attr.attribute_name='Dye';attr.location=(-650,220)
ramp=tree.nodes.new('ShaderNodeValToRGB');ramp.location=(-425,220)
for stop,index,value in zip(ramp.color_ramp.elements,(0,7),(.49,.51)):
 stop.position=value;stop.color=mats[index].diffuse_color
tree.links.new(attr.outputs['Fac'],ramp.inputs['Fac'])
tree.links.new(ramp.outputs[0],tree.nodes.get('Principled BSDF').inputs['Base Color'])
parents=[-1,0,1,1,0,2,3,0,7,0,0]
# The reference is 570 x 772. Local units are 100 pixels, with the feet at y=690.
tilt=.43
def local(x,y):
 return Vector(((x-190)*cos(tilt)+(y-470)*sin(tilt),0,(x-190)*sin(tilt)-(y-470)*cos(tilt)))/100
L,R=local(230,273),local(338,363)
locs=[(0,0,0),(-.10,0,2.2),L,R,(1.07,.36,.50),local(252,150)-L,local(449,335)-R,(-.73,-.36,.32),(0,0,1.68)]
names=['Cloak','Mask','Ear.L','Ear.R','Branch','Tip.L','Tip.R','Shadow arm','Shadow paw','Eye.L','Eye.R']
def eye_location(x,z):
 # Position the two real eyes just above the fabric.
 w,d=(.97,.80) if x<0 else (.953,.786)
 return (x,-d*sqrt(1-(x/w)**2)-.029,z)
locs.extend([eye_location(-.26,1.14),eye_location(.23,1.18)])
def smooth(a,b,t):
 u=max(0,min(1,(t-a)/(b-a)))
 return u*u*(3-2*u)
def pose(k,t):
 a=t*tau;h=sin(a);f=cos(a)
 # Each gesture is a local pose. Travel and screen placement belong to PokeTrail.
 if k==0:a*=2
 power={0:.39,30:.65,100:.91,550:.83,461:.24,560:.22}.get(k,.16)
 pulse=lambda x:-.132*exp(4*(cos(x)-1))+.094*sin(x)+.033*cos(2*x-2.4)
 squish=power*pulse(a)*(.5-.5*cos(a) if k==0 else 1)
 hit=power*(pulse(a-.74)-(pulse(-.74)*(.5+.5*cos(a)) if k==0 else 0))
 lift=power*(.47 if k==100 else .32)*sin(.5*a)**2
 nod=tilt+.06*h+hit*.55
 peek=0;fold=0;chin=0;gaze=0;blink=0;wag=0;wave=0;reach=0;lean=0
 def window(start,top,end,stop):
  return smooth(start,top,t)*(1-smooth(end,stop,t))
 if k==10: # peers out, hesitates, then offers a timid wave
  peek=window(.06,.28,.71,.97)
  gaze=-.42*peek+.22*window(.5,.66,.72,.94)
  nod-=.37*peek;lean=-.106*peek
  reach=window(.29,.51,.72,.92)
  wave=.39*sin(6*a)*reach
  blink=window(.17,.21,.23,.28)
 elif k==450: # startle: duck inside the cloth
  fold=window(.1,.36,.53,.81)
  blink=fold;nod+=.39*fold;chin=.25*fold
  squish-=.14*fold;wag=-.17*fold
 elif k==550: # a little hop and a shadow-hand greeting
  reach=window(.03,.27,.68,.94)
  wave=.54*sin(2.5*a)*reach
  nod-=.40*reach;wag=.17*sin(2*a);lift+=.17*reach
 elif k==560:
  peek=window(.04,.35,.63,.96)
  gaze=.54*peek;nod-=.58*peek;lean=.115*peek
  wag=.14*peek
 elif k==461: # the fingers catch the pointer
  reach=1;wave=.095*h;lean=.06*h
  nod+=.18+.07*h;wag=-.12*f
 elif k==155:
  fold=window(0,.18,.27,.74);squish-=.17*fold
  nod+=.23*fold-.12*window(.48,.64,.75,1)
 elif k in (150,151):
  fold=smooth(0,1,t) if k==150 else 1
  chin=.13*fold;nod-=.28*fold;wag=.14*fold
 elif k in (280,281,282):
  fold={280:smooth(0,1,t),281:1,282:1-smooth(.1,.9,t)}[k]
  blink=fold;chin=.32*fold;wag=.16*fold;lift=0
  nod=tilt+.62*fold+.024*h
  squish=-.145*fold+.016*h
  if k==282:nod-=.22*window(.55,.78,.82,1)
 elif k==511:
  nod+=.34*sin(2*a);gaze=.26*h;wag=.18*f
 elif k==778: # head slumps first, two small attempts to straighten it
  fold=window(.02,.19,.72,.97)
  nod+=.94*fold-.20*window(.49,.56,.58,.64)-.16*window(.89,.96,.97,1)
  chin=.16*fold;blink=window(.12,.22,.47,.56);wag=.18*fold
  reach=window(.46,.59,.81,.98);wave=.25*sin(3*a)*reach
 elif k==779: # tuck the ears on a wheel roll
  fold=1;chin=.38;nod=.78;blink=.92;wag=.33;squish=-.18
 def scale(x):return ((1+x)**-.5,(1+x)**-.5,1+x)
 def lag(delay):return sin(a-delay)+sin(delay)*(.5+.5*cos(a)) if k==0 else sin(a-delay)
 return [((0,0,lift),(.022*h,.073*power*h+lean,0),scale(squish)),
 (locs[1],(chin+.025*h-.42*hit,nod,.061*h+gaze),scale(-.64*squish+.57*hit)),
 (locs[2],(.17*power*h,-.48*fold+.12*peek-.16*power*lag(1.24)+.7*hit,0),scale(.035*h)),
 (locs[3],(-.16*power*h,(-.52 if k==778 else .53)*fold-.135*peek+.16*power*lag(1.69)-.78*hit,0),scale(-.03*h)),
 (locs[4],(.14*h,wag+.068*lag(1.95)-.4*hit,.14*h),scale(-.5*squish)),
 (locs[5],(.11*power*h,-.43*fold-.20*power*lag(2.25),0),scale(0)),
 (locs[6],(-.09*power*h,(.14 if k==778 else .38)*fold+.23*power*lag(2.73),0),scale(0)),
 (locs[7],(.16,-1.04+.08*wave,0),(.08+.92*reach,.08+.92*reach,.06+.94*reach)),
 (locs[8],(0,.94+wave,0),(1,1,1)),
 (locs[9],(0,0,0),(1,1,1-.91*blink)),
 (locs[10],(0,0,0),(1,1,1-.91*blink))]
nodes=[];bind=[];verts=[];faces=[]
for i,p in enumerate(parents):
 o=b.data.objects.new(names[i],None);s.collection.objects.link(o);nodes.append(o);o.empty_display_size=.14
 if p>=0:o.parent=nodes[p]
 bind.append((bind[p] if p>=0 else Matrix.Identity(4))@Matrix.Translation(locs[i]))
for j in range(49):
 for o,(l,r,sc) in zip(nodes,pose(0,j/48)):
  o.location=l;o.rotation_euler=r;o.scale=sc
  for key in ['location','rotation_euler','scale']:o.keyframe_insert(data_path=key,frame=j+1)
s.frame_start=1;s.frame_end=48;s.frame_set(1);s.render.fps=24
def mesh(name,i,c,v,fs):
 m=b.data.meshes.new(name);m.from_pydata(v,[],fs);m.materials.append(mats[c]);m.update()
 o=b.data.objects.new(name,m);s.collection.objects.link(o);o.parent=nodes[i]
 for p in m.polygons:p.use_smooth=True
 base=len(verts)
 def tone(q):
  x,y,z=q
  if i==1:
   u=x*cos(tilt)+z*sin(tilt)
   return z*cos(tilt)-x*sin(tilt)-.94+.32*(u-.26)**2
  if i==0:return z-1.70+.41*x*x
  return 1
 for q in m.vertices:
  uv=max(.04,min(.96,.5+tone(q.co)*.32))
  verts.append((*[x*.1 for x in bind[i]@q.co],*q.normal,0,uv,i,0,0,0,1,0,0,0))
 if c==0:
  field=m.attributes.new('Dye','FLOAT','POINT')
  for q in m.vertices:field.data[q.index].value=verts[base+q.index][7]
 m.calc_loop_triangles()
 for tri in m.loop_triangles:faces.append((*[base+x for x in tri.vertices],c,0))
def loft(name,i,c,rows,n=24,skirt=False):
 v=[];fs=[]
 if name in ('Folded ear','Wood tail','Ragged hem'):
  smooth=[]
  for j in range(len(rows)-1):
   a,b0,c0,d0=[Vector(rows[max(0,min(len(rows)-1,k))]) for k in (j-1,j,j+1,j+2)]
   for t in (0,.333,.667):
    smooth.append(.5*(2*b0+(c0-a)*t+(2*a-5*b0+4*c0-d0)*t*t+(-a+3*b0-3*c0+d0)*t*t*t))
  rows=smooth+[rows[-1]]
 for j,(x,y,z,w,d) in enumerate(rows):
  for k in range(n):
   a=tau*k/n
   wave=cos(9*a+.38*sin(3*a)+.35*z)
   drape=exp(-max(0,z-.21)*4.5) if skirt else 0
   u=1+(.105*wave+.044*sin(5*a)+.018*sin(17*a))*drape

   v.append((x+w*cos(a)*u,y+d*sin(a)*u,z+(.122*wave+.067*sin(4*a)+.025*sin(3*a))*drape))
   if j:
    e=j*n+k;g=j*n+(k+1)%n;fs.append((e-n,g-n,g,e))
 fs.extend([tuple(reversed(range(n))),tuple(range(len(v)-n,len(v)))])
 mesh(name,i,c,v,fs)
def oval(name,i,c,x,y,z,w,d,h,n=16):
 loft(name,i,c,[(x,y,z+h*sin(a*.31),w*cos(a*.31),d*cos(a*.31)) for a in range(-5,6)],n)
# A flared hem with individual notches across the front edge.
def sample(rows,x):
 for a,b0 in zip(rows,rows[1:]):
  if x<=b0[0]:
   t=max(0,(x-a[0])/(b0[0]-a[0]))
   return tuple(u+(v-u)*t for u,v in zip(a[1:],b0[1:]))
 return rows[-1][1:]
hem=[(-1,.53),(-.78,.31),(-.59,.025),(-.34,.20),(-.12,.10),(.03,.03),(.15,.14),(.58,.002),(.59,.255),(1,.24)]
body=[(.19,1.74,1.02),(.396,1.30,.96),(.56,1.13,.91),(.83,1.06,.87),(1.14,.97,.80),(1.42,.85,.72),(1.68,.71,.62),(1.87,.53,.52),(2.03,.55,.45),(2.19,.48,.43),(2.37,.49,.40),(2.54,.26,.27)]
n=80;v=[];fs=[]
for j,(z,w,d) in enumerate(body):
 for k in range(n):
  a=tau*k/n;u=cos(a);t=sin(a)
  ht=sample(hem,u)[0] if t<0 else .40+.05*cos(9*a)
  if j==0 and t>=0:ht=sample(hem,u)[0]+.43*abs(t)
  px=w*u
  if j==0:px=1.74*u+.06
  if j==1:px=1.21*u-.025
  v.append((px,d*t*(1+.022*sin(8*a)),ht if j==0 else z+(.51*(ht-.23) if j==1 else 0)))
  if j:
   e=j*n+k;g=j*n+(k+1)%n;fs.append((e-n,g-n,g,e))
# Raise the underside inside the cloth, clear of the front points.
v.append((0,0,.54))
fs.extend((k,len(v)-1,(k+1)%n) for k in range(n))
fs.append(tuple(range(len(v)-n-1,len(v)-1)))
mesh('Ragged hem',0,0,v,fs)
oval('Shadow',0,1,0,0,.292,1.17,.83,.087)
for x,z,w in [(-1.24,.215,.52),(-.42,.145,.19),(.27,.106,.18),(1.15,.16,.275)]:
 oval('Foot',0,1,x,-.21,z,w,.29,.095)
for i in (9,10):oval('Peep',i,1,0,0,0,.059,.067,.212)
# A tapered shadow folds completely under the hem at rest.
loft('Shadow ribbon',7,1,[(0,0,0,.14,.14),(-.1,0,.42,.145,.115),(-.08,0,.83,.105,.092),(.038,0,1.32,.12,.10),(0,0,1.73,.135,.11)],14)
oval('Mitten',8,1,0,0,.18,.259,.137,.292)
for side in [-1,0,1]:
 loft('Claw',8,1,[(side*.14,0,.28,.105,.095),(side*.20,0,.45,.091,.084),(side*.26,-.04,.63-.12*abs(side),.062,.062),(side*.28,-.12,.78-.13*abs(side),.013,.011)],12)
# Mask cross-sections in the local neck frame. The chin is asymmetric.
profile=[(-.04,-.06,.07,.12),(0,-.37,.36,.47),(.06,-.68,.726,.69),(.13,-.84,.95,.82),(.25,-.98,1.12,.93),(.45,-1.14,1.26,1.018),(.70,-1.33,1.35,1.077),(.9,-1.415,1.377,1.09),(1.055,-1.43,1.373,1.097),(1.27,-1.366,1.352,1.08),(1.53,-1.23,1.29,1.02),(1.8,-1.07,1.116,.926),(2.02,-.929,.81,.79),(2.23,-.68,.47,.59),(2.365,-.5,.071,.34),(2.42,-.33,-.19,.08)]
def hood(z):
 l,r,d=sample(profile,z)
 return (l+r)*.5,(r-l)*.5,d
loft('Cloth hood',1,0,[((l+r)*.5,0,z,(r-l)*.5,d) for z,l,r,d in profile],72)
# Sweep elliptical sections normal to a bent centreline, including a flat end.
def sweep(name,i,c,rows,depth=0):
 v=[];fs=[];n=24
 def point(x,y):
  if i==4:return Vector(((x-307)/100,0,(640-y)/100))
  return local(x,y)-(bind[i].translation-bind[1].translation)
 centers=[point(r[0],r[1]) for r in rows]
 for j,(_,_,w,d) in enumerate(rows):
  tangent=(centers[min(j+1,len(rows)-1)]-centers[max(0,j-1)]).normalized()
  right=Vector((tangent.z,0,-tangent.x))
  for k in range(n):
   a=tau*k/n
   offset=Vector((0,0,0))
   if j==0 and i in (5,6):
    offset=tangent*(.094*cos(a+.45)+.058*cos(3*a+.9))
   v.append(centers[j]+offset+right*(w*cos(a)/100)+Vector((0,depth+d*sin(a)/100,0)))
   if j:
    e=j*n+k;g=j*n+(k+1)%n;fs.append((e-n,g-n,g,e))
 fs+=[tuple(reversed(range(n))),tuple(range(len(v)-n,len(v)))]
 mesh(name,i,c,v,fs)
sweep('Left ear',2,0,[(227,286,47,31),(233,250,46,30),(242,209,42,27),(250,173,36,23),(254,135,30,18)])
sweep('Left ink',5,1,[(252,150,33,22),(255,135,32,21),(263,120,32,20),(276,100,23,17),(273,83,15,13),(275,62,15,10),(287,47,11,8),(299,35,2,2)])
sweep('Right ear',3,0,[(325,370,41,32),(365,359,39,27),(399,345,34,24),(429,336,29,20),(460,332,23,16)],.21)
sweep('Right ink',6,1,[(446,334,27,19),(462,333,27,19),(479,341,26,18),(494,357,22,14),(514,379,16,10),(530,400,9,7),(536,411,2,2)],.21)
def pen(name,c,pts,w):
 v=[];fs=[]
 for j,(x,y) in enumerate(pts):
  tangent=(local(*pts[min(j+1,len(pts)-1)])-local(*pts[max(0,j-1)])).normalized()
  width=w*(1+.082*sin(j*1.7)+.058*sin(j*.51))*min(1,.36+.39*min(j,len(pts)-1-j))/100
  for side in [-1,1]:
   X,_,Z=local(x,y)+side*width*Vector((tangent.z,0,-tangent.x))
   mid,W,D=hood(Z)
   Y=-D*sqrt(max(.005,1-((X-mid)/W)**2))-.022-(.009 if c==2 else 0)
   v.append((X,Y,Z))
  if j:
   u=j*2;fs.append((u-2,u-1,u+1,u))
 mesh(name,1,c,v,fs)
def line(name,c,points,w):
 pts=[]
 for a,b0 in zip(points,points[1:]):
  steps=max(2,int((Vector(b0)-Vector(a)).length/2))
  pts.extend([Vector(a).lerp(Vector(b0),j/steps) for j in range(steps)])
 pen(name,c,pts+[points[-1]],w)
for x,y,rx,ry,theta in [(193,321,19,29,-.81),(308,374,26,33,-.40)]:
 for j in range(3):
  pts=[]
  for k in range(58):
   a=.12*k+1.4*j
   u=(rx-j*4.0)*cos(a)+1.8*sin(3*a+j)
   v=(ry-j*4.4)*sin(a)+1.6*sin(4*a-j)
   pts.append((x+u*cos(theta)+v*sin(theta)+j-1,y-u*sin(theta)+v*cos(theta)))
  pen('Ink oval',2,pts,1.97)
 line('Scribble',2,[(x-11,y+15),(x+15,y-10),(x-14,y+1),(x+9,y-16),(x-8,y-11),(x-1,y+14),(x+12,y-1)],2.35)
for j in range(6):
 line('Left rouge',3,[(116+j*7,345-j*7+abs(j-3)*2),(121+j*7,360-j*5),(128+j*6,370-j*6)],4)
 line('Right rouge',3,[(274-j*4,426+9*j),(295-j*4,423+10*j),(316-j*4-abs(2-j)*3,428+9*j)],4.25)
line('Smile',2,[(155,355),(154,374),(156,397),(158,402),(193,402),(200,404),(209,426),(214,429),(231,430),(237,434),(248,453),(255,454),(279,446),(282,444)],6.1)
sweep('Twig',4,4,[(307,640,6,7),(347,603,10,10),(331,579,13,11),(361,554,14,13),(351,522,19,16)])
sweep('Split timber',4,4,[(351,539,17,20),(360,521,31,26),(390,499,37,31),(426,475,41,31),(458,460,39,27),(467,459,35,19)])
oval('Cut edge',4,5,1.549,-.23,1.785,.13,.071,.371,24)
oval('End grain',4,6,1.553,-.268,1.789,.109,.055,.349,24)
for x,y,w in [(373,506,55),(391,511,22)]:
 sweep('Grain',4,5,[(x,y,.5,1),(x+w*.45,y-w*.32,1.9,1),(x+w,y-w*.60,.4,.4)],-.316)
def pack(fmt,*v):return struct.pack('<'+fmt,*v)
clips=[0,10,30,100,150,151,155,280,281,282,450,461,511,550,560,778,779]
raw=bytearray(b'TRAIL2M1'+pack('7I',778,len(nodes),len(verts),len(faces),len(mats),0,len(clips)))
for i,M in enumerate(bind):
 m=M.inverted();m.translation*=.1
 raw+=pack('ii12f',parents[i],[0,1,4,4,5,12,12,0,7,2,2][i],*[x for row in list(m)[:3] for x in row])
for v in verts:raw+=pack('8f4B4f',*v)
for f in faces:raw+=pack('HHHBB',*f)
for i,c in enumerate(colors):
 if i==0:
  raw+=pack('3I',0,1,128)
  for j in range(128):raw+=pack('I',0xff000000+(c if j<63 else 0xcebf99 if j<65 else colors[7]))
 else:raw+=pack('4I',0,1,1,0xff000000+c)
for k in clips:
 raw+=pack('3If',k,49,len(nodes),{0:2,10:2.1,281:3.6,778:2.07}.get(k,.8))+bytes([1]*len(nodes))
 for j in range(49):
  for l,r,sc in pose(k,j/48):
   q=Euler(r).to_quaternion();raw+=pack('10f',*[x*.1 for x in l],q.x,q.y,q.z,q.w,*sc)
Path('portable/models/6.ptm').write_bytes(pack('I',len(raw))+zlib.compress(raw,9))
runpy.run_path('source/pack.py')['write_checks']()
Path('bin').mkdir(exist_ok=True)
print(len(verts),len(faces))
b.ops.object.camera_add(location=(.79,-20,3.28));cam=s.camera=b.context.object
cam.rotation_euler=(Vector((.79,0,3.28))-cam.location).to_track_quat('-Z','Y').to_euler();cam.data.type='ORTHO';cam.data.ortho_scale=7.45
s.render.engine='CYCLES';s.cycles.samples=5;s.render.film_transparent=True
s.world=b.data.worlds.new('Studio');s.world.color=(.73,.73,.73)
s.view_settings.view_transform='Standard'
b.ops.object.light_add(type='AREA',location=(-4,-6,9));o=b.context.object;o.data.energy=510;o.data.shape='DISK';o.data.size=5;o.rotation_euler=(Vector((0,0,3))-o.location).to_track_quat('-Z','Y').to_euler()
s.render.resolution_x=s.render.resolution_y=720;s.render.resolution_percentage=100
b.ops.object.light_add(type='AREA',location=(5,-3,4));o=b.context.object;o.data.energy=275;o.data.size=5;o.rotation_euler=(Vector((0,0,3))-o.location).to_track_quat('-Z','Y').to_euler()
s.render.filepath=str(Path('bin/mimikyu.png').resolve())
b.ops.wm.save_as_mainfile(filepath=str(Path('bin/Mimikyu.blend').resolve()))
b.ops.render.render(write_still=True)
