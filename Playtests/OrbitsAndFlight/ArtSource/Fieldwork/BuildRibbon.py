"""Upper bench, cut face and dry stream terraces for the express corridor."""
from pathlib import Path
import sys
sys.dont_write_bytecode=True
sys.path.insert(0,str(Path(__file__).parent))
from Workshop import *
begin('Ribbon')
from BasinStone import cap,rough,cold,ochre,grit,rind,rand
rand.seed(36107)

def bluff(name,length,width,h,count,mat,face,tilt,phase):
    # The same basal contact controls the back slope and the hanging beds.
    # A continuous buried skirt takes up small differences in the ground grade.
    v=[];f=[]
    template=[(-.401,None),(-.468,.034),(-.413,.206),(-.307,.42),(-.262,.489),
              (-.289,.559),(-.269,.769),(-.19,.873),(-.134,.948),(.058,.97),
              (.249,.747),(.32,.511),(.468,.063),(.383,None)]
    n=len(template)
    for i in range(count+1):
        t=i/count
        q=t*tau+phase
        gain=.051+(.62+.35*abs(cos(1.81*q))+.067*cos(6.*q))*pow(sin(t*pi),.688)
        ztop=h*gain
        bend=width*(.078*sin(q)+.066*cos(q*2.31))
        depth=width*(.44+.49*pow(sin(t*pi),.59)+.14*cos(q*2.8))
        x0=length*(t-.5)
        for j,(y,z) in enumerate(template):
            x=x0+rand.uniform(-.171,.171)*length/count
            u=bend+(y+rand.uniform(-.018,.018))*depth
            dz=-.61*h if z is None else ztop*(z+rand.uniform(-.034,.034))+.034*h*cos(q*3.1)
            v.append((x,u,dz+tilt*u*sin(t*pi)))
        if i==0:continue
        for j in range(n):
            a=(i-1)*n+j;b=(i-1)*n+(j+1)%n
            f.append((a,b,b+n,a+n))
    for i in (0,count):
        k=len(v)
        v.append(tuple(sum(v[i*n+j][a] for j in range(n))/n for a in range(3)))
        for j in range(n):f.append((k,i*n+j,i*n+(j+1)%n))
    rough(name,v,f,mat)
    for j in range(26):
        t=(j+.41)/26
        q=t*tau+phase
        slope=sin(t*pi)
        x=length*(t-.5)
        y=width*(.078*sin(q)+.066*cos(q*2.31)-.229*slope-.059)
        rise=h*slope*(.662+.351*abs(cos(1.81*q)))
        cap('Cooling joint',x,y,-.036,length/25*rand.uniform(.37,.92),width*rand.uniform(.067,.14),
            rise*rand.uniform(.663,.927),face if j%5 else mat,.079*cos(t*19.),True,rand.randint(5,7))
    for j in range(53):
        t=rand.uniform(.067,.945)
        x=length*(t-.5)
        y=-(.28+.376*rand.random())*width
        r=(.036+.136*rand.random())*h
        cap('Stripped lag',x,y,-.071,r*1.794,r*1.26,r*(.351+.532*sin(t*pi)),
            grit if j%3 else mat,rand.uniform(-.337,.415),False,6)
part('OldDivide')
bluff('Uphill shoulder',102.,39.,12.1,49,ochre,cold,.063,1.58)
close()
part('DarkParting')
bluff('Fractured lava tongue',71.,25.5,6.83,41,rind,cold,-.068,.297)
close()
part('BraidedFan')
bluff('Outer terrace',54.,21.,4.3,29,ochre,rind,.048,3.837)
close()
finish()
