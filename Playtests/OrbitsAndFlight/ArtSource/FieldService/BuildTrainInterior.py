"""Fit the Meridian observation car on the existing rail and door datums."""
import bpy
from pathlib import Path
import math
import json
import sys

root=Path(__file__).resolve().parent
models=root.parents[2]/'Production/Modeling'
sys.path.insert(0,str(models/'Shared'))
sys.dont_write_bytecode=True
from BlenderKit import Family,collection

bpy.ops.wm.open_mainfile(filepath=str(models/'Train/MeridianExpress.blend'))
bpy.context.preferences.filepaths.save_version=0
source=bpy.data.collections['Carriage and running gear']
source.hide_viewport=False
bpy.context.view_layer.update()
kit=Family.__new__(Family)
kit.root,kit.output=root,collection('Observation car delivery')
kit.parts,kit.exports,kit.export_objects,kit.maps={},{},{},{}
kit.finishes=json.loads((models/'Train/SurfaceLibrary.json').read_text())
kit.scene=bpy.context.scene
kit.source=source
for ob in list(source.objects):
    if ob.name.split('.')[0] in ('Seat plinth','Woven squab','Raked seat back','Backrest welt','Ribbed observation roof'):
        bpy.data.objects.remove(ob,do_unlink=True)
for ob in list(bpy.data.collections['Applied delivery meshes'].objects):
    bpy.data.objects.remove(ob,do_unlink=True)
dark='TractionIron'
cream='EnamelCream'
red='TransitTeal'
metal='AxlePolish'
cloth='SaddleWeave'
gasket='WindowGasket'
brass='DoorBrass'

sys.path.insert(0,str(root))
from CarPressureGlass import fit
fit(kit,source)
# Rounded rain channels and radiused canopy returns clear of the corner lights.
section=[]
for x,w,b,t,r in ((0,1.85,3.81,4.39,.18),(6.5,1.85,3.81,4.39,.18),
                    (7.50,1.85,3.81,4.385,.18),(7.93,1.832,3.8,4.35,.175),
                    (8.34,1.786,3.77,4.27,.165),(8.80,1.68,3.71,4.10,.13),
                    (9.11,1.55,3.65,3.98,.12),(9.42,1.389,3.56,3.845,.10),
                    (9.75,1.177,3.45,3.71,.088),(10.,.98,3.36,3.57,.07)):
    yz=[]
    for cy,cz,start in ((w-r,b+r,-90),(w-r,t-r,0),(-w+r,t-r,90),(-w+r,b+r,180)):
        for j in range(6):
            a=math.radians(start+18*j)
            yz.append((cy+r*math.cos(a),cz+r*math.sin(a)))
    section.append([(x,y,z) for y,z in yz])
kit.loft('Formed observation roof',[[(-x,y,z) for x,y,z in row] for row in section[:0:-1]]+section,
         [cream,red],lambda i,j:1 if j in (1,2,3,18,19,20) else 0,smooth=53)

for s in (-1,1):
    y=s*1.05
    for x in (-6.10,-4.60,4.65,6.13):
        prior={o.name for o in source.objects}
        # A service seat accepts a complete field pack. The cavity leaves
        # the regulator and shoulder straps in free space. The slim shoulder
        # cheeks and low lumbar pad transfer the load into the side rails.
        field=(s==1 and x==4.65) or (s==-1 and x==-4.60)
        level=.059 if field else 0.
        kit.box('Floor anchor',(x,y,1.5965),(.44,.39,.063),dark,.023)
        for dx in (-.158,.158):
            kit.beam('Swept chair support',(x+dx*.8,y,1.617),(x+dx,y,1.88-level),.065,.32,metal,.018)
            kit.box('Isolation block',(x+dx,y,1.87-level),(.091,.47,.064),gasket,.012)
        # The lower leg inclines back under the knee. Clear its measured
        # 268 mm station while retaining the original lumbar support datum.
        take=.108 if field else 0.
        kit.box('Seat pan shell',(x-take*.5,y,1.90-level),(.666-take,.624,.061),cream,.029)
        kit.box('Squab',(x+.01-take*.5,y,1.983-level),(.710-take,.624,.154),cloth,.068,.37)
        for side in (-1,1):
            yy=y+side*.289
            kit.box('Cushion bolster',(x-.01-take*.28,yy,2.005-level*.57),(.622-take*.56,.078,.139),cloth,.037)
            kit.tube('Rolled piping',(x-.274,yy+side*.039,2.009-level*.57),(x+.27-take*.56,yy+side*.039,2.009-level*.57),.0045,gasket,sides=8)
        def seat(label,dx,dy,z,dims,mat,r):
            incline=-.035 if field else -.117
            p=kit.box(label,(x+dx+incline*(z-2.29),y+dy,z),dims,mat,r)
            p.rotation_euler.y=incline
        if field:
            seat('Recessed pack pan',-.543,0,2.388,(.051,.668,.877),cream,.019)
            seat('Recess lining',-.505,0,2.392,(.042,.562,.826),gasket,.017)
            seat('Lumbar support',-.274,0.,2.068,(.169,.507,.176),cloth,.057)
            for side in (-1.,1.):
                y0=side*.308
                seat('Shoulder cheek',-.392,y0,2.376,(.276,.051,.834),dark,.023)
                seat('Support bumper',-.271,y0,2.347,(.119,.079,.711),cloth,.035)
                seat('Stretcher bracket',-.397,y0,1.965,(.311,.055,.161),metal,.014)
                seat('Heel buffer',-.388,side*.232,2.068,(.243,.051,.148),gasket,.017)
                seat('Full length grip',-.541,y0,2.494,(.105,.079,.435),metal,.019)
            seat('Roller cap',-.529,0.,2.83,(.128,.677,.058),gasket,.024)
        else:
            seat('Pressed back shell',-.366,0,2.268,(.068,.642,.68),cream,.032)
            seat('Lower back cushion',-.292,0,2.184,(.127,.607,.328),cloth,.058)
            seat('Shoulder rest',-.305,0,2.471,(.116,.611,.25),cloth,.048)
            seat('Head pad',-.32,0,2.619,(.154,.478,.114),cloth,.054)
            seat('Back pocket',-.407,0,2.267,(.021,.45,.239),dark,.010)
            seat('Pocket welt',-.422,0,2.374,(.019,.458,.021),brass,.004)
        grip=-.664 if field else -.496
        for side in (-1,1):
            if not field:seat('Back bolster',-.274,side*.279,2.313,(.159,.085,.522),cloth,.040)
            seat('Chair hinge',-.356,side*.288,1.995-level,(.081,.037,.204),metal,.012)
            kit.tube('Hinge cap',(x-.319,y+side*.294,1.972-level),(x-.319,y+side*.32,1.972-level),.034,brass,sides=20)
            kit.tube('Backrest grab leg',(x+grip+.097,y+side*.17,2.49),(x+grip,y+side*.17,2.515),.019,metal,sides=12)
            kit.box('Elbow pad',(x+.015,y+side*.341,2.23),(.437,.067,.054),gasket,.021)
            kit.box('Armrest mounting',(x-.151,y+side*.333,2.132-level*.5),(.053,.046,.184+level),metal,.012)
            kit.box('Upholstery welt',(x+.015,y+side*.343,2.212),(.42,.071,.011),brass,.004)
        kit.tube('Backrest handhold',(x+grip,y-.183,2.515),(x+grip,y+.183,2.515),.023,brass,sides=16)
        # Crown 495 mm unloaded or 436 mm under a field pack. Lower the
        # complete seat assembly, including arms, bolts and grab.
        for part in source.objects:
            if part.name not in prior:part.location.z-=.275
    kit.box('End wall',(s*8.17,0,1.78),(.102,2.71,.631),cream,.05)
    kit.box('Window sill',(s*8.13,0,2.094),(.322,2.67,.063),gasket,.024)
    kit.box('Return inset',(s*8.088,0,1.787),(.073,2.38,.388),red,.034)
    for yy in (-.91,.91):
        for j in range(4):
            kit.box('Recessed convector slot',(s*8.047,yy,1.71+j*.057),(.011,.364,.024),dark,.005)
    for yy in (-1.32,1.32):
        kit.beam('Padded sill return',(s*7.53,yy,2.123),(s*8.2,yy,2.116),.123,.078,gasket,.025)

kit.export('MeridianExpress',list(source.objects))
bpy.ops.wm.save_as_mainfile(filepath=str(root/'MeridianExpress.blend'),compress=True)
print(kit.exports['MeridianExpress'])
