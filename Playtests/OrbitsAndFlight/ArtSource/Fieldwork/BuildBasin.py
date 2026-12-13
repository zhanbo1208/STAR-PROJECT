"""Weathered basalt lenses, bedding and spoil on the old Meridian fan.
The apron tangent plane and dry-joint material set are shared with Quarry 04.
"""
from pathlib import Path
import sys,random
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).resolve().parent))
from Workshop import *
begin('Basin')
from BasinStone import cap,shelf,cold,ochre,grit,rind,rand

part('ValleyScarp')
shelf('Scoured shelf',27.,5.3,28,.68,rind)
for j in range(17):
    t=(j+.12)/17.
    x=(t-.5)*24.
    pos=-1.617+.741*sin(x*.261)
    cap('Joint end',x,pos,.064,rand.uniform(.84,2.11),rand.uniform(.74,1.59),
        rand.uniform(.44,1.237)*(.34+.77*sin(t*pi)),cold if j%7 else rind,.23,True,rand.randint(5,7))
for j in range(49):
    x=rand.uniform(-13.,13.);y=rand.uniform(-4.12,-2.06)
    r=rand.uniform(.164,.446)
    cap('Spall',x,y,-.013,r*1.144,r*.8,r*.523+.025,grit if j%4 else cold,rand.random(),False,6)
close()
part('WindShelf')
shelf('Lag deposit',20.,3.771,19,.38,ochre)
for j in range(11):
    x=-9.6+j*1.892
    cap('Wet season parting',x,-1.3+.36*sin(x*.86),.024,rand.uniform(.97,1.66),rand.uniform(.49,1.1),
        rand.uniform(.16,.416),rind if j%4 else grit,.046,True,7)
for j in range(22):
    x=rand.uniform(-10.,10.);y=rand.uniform(-2.78,-1.56)
    r=rand.uniform(.077,.341)
    cap('Gravel',x,y,-.006,r*1.374,r*.861,r*.52,grit,rand.uniform(-.16,.15),False,5)
close()

part('CrushedToe')
for j in range(66):
    along=rand.uniform(-5.,5.)
    r=rand.uniform(.023,.176)*(.69+.41*cos(along*1.36))
    v=rand.gauss(0.,.317)
    cap('Spoil',along,v*.82,-.002,r*1.31,r,.741*r,grit if j%3 else rind,rand.uniform(-.51,.49),False,5)
close()
part('WashRidge')
shelf('Earth bank',24.,7.1,23,.47,ochre)
for j in range(7):
    t=(j+.381)/7.
    x=(t-.5)*22.
    cap('Basal sheet',x,-2.05-.651*cos(x*.415),.024,rand.uniform(1.27,2.71),rand.uniform(.97,1.48),
        rand.uniform(.22,.543),ochre if j%4 else rind,.226,False,10)
close()
finish()
