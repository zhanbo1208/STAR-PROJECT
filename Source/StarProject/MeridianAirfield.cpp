#include "MeridianExterior.h"
#include "SurveyPort.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"

namespace MeridianExterior
{
void FKit::Airfield(const ASurveyPort& Port,TFunctionRef<double(double,double)> Ground)
{
    // Sample the actual landing floors: both wings can move independently of
    // the survey origin. Neither façades nor the maintenance yard span a well.
    auto Pad=[&](int I){return Port.GetActorTransform().InverseTransformPosition(Port.PadPosition(I))*.01;};
    const FVector Up=FVector::UpVector;
    auto Footing=[&](double X,double Y,double W,double D){
        double Top=Ground(X,Y),Low=Top;
        for(int I=-1;I<=1;++I)for(int J=-1;J<=1;++J){
            const double Z=Ground(X+I*W*.5,Y+J*D*.5);
            Top=FMath::Max(Top,Z);Low=FMath::Min(Low,Z);
        }
        Top+=.32;Low-=1.;
        const FVector Slab(X,Y,(Low+Top)*.5),Size(W,D,Top-Low);
        Box("FacadeStone",Slab,Size);
        Box("DistrictCollision",Slab,Size);
        return FVector(X,Y,Top);
    };
    // The existing surveyed control tower and passenger concourse stay put.
    Add("TowerLouvres",{-65.,78.,0.});
    const FVector Terminal=Port.RailPoint(0)-Up*.30;
    for(double Side:{-1.,1.}){
        const FVector Edge=Terminal+FVector(Side*40.6,58.75,0.);
        for(double Height:{1.3,6.92,16.75,18.4}){
            Box(Height>16.?"FacadeIvory":"FacadeTeal",Edge+Up*Height,{.86,91.,.68});
            Box("FacadeOxide",Edge+FVector(.44*Side,0,Height-.35),{.12,91.,.14});
        }
        for(int Bay=-7;Bay<=7;++Bay){
            const FVector P=Edge+FVector(.1*Side,Bay*6.35,8.9);
            Box("FacadeOxide",P,{.68,.42,17.8});
            Box("FacadeIvory",P+FVector(Side*.35,0.,0.),{.16,.16,17.8});
        }
        // Secondary processing halls, clear of the transfer shafts at y=196.
        const FVector Hall=Footing(Terminal.X+Side*134.,135.,40.,87.);
        Add("TerminalHall",Hall,FVector::OneVector,FRotator(0.,Side<0.?180.:0.,0.).Quaternion());
        Box("DistrictCollision",Hall+Up*7.25,{23.,76.,14.5});
        for(int I=-1;I<=1;++I){
            const FVector P=Hall+FVector(-Side*23.,I*26.,0.);
            Box("FacadeTeal",P+Up*4.35,{12.,24.5,.63});
            Box("FacadeIvory",P+Up*4.65,{12.5,24.8,.16});
            for(int End:{-1,1})Box("FacadeSteel",P+FVector(-Side*5.,End*11.,1.85),{.36,.36,4.6});
        }
    }
    for(int Wing=0;Wing<2;++Wing){
        const FVector Mid=(Pad(Wing*6+1)+Pad(Wing*6+4))*.5;
        // Folded headhouse over the passenger spine, wholly inside the
        // 24-metre strip. The glazed crest stays below the flight beacons.
        Box("FacadeSteel",Mid+Up*120.36,{366.,22.4,.72});
        Box("FacadeTeal",Mid+Up*121.2,{361.,10.6,1.25});
        for(int K=-14;K<=14;++K){
            const FVector P=Mid+FVector(K*12.4,0,122.1);
            Box("FacadeIvory",P,{11.96,12.,.64});
            for(int S:{-1,1}){
                Box("FacadeOxide",P+FVector(0,S*8.65,-.93),{11.94,3.5,1.});
                for(int V=-2;V<=2;++V)
                    Box("FacadeSteel",P+FVector(V*2.1,S*8.65,-.35),{1.45,2.6,.29});
            }
        }
        for(int Index=0;Index<6;++Index){
            const FVector P=Pad(6*Wing+Index);
            const double Sign=Index<3?-1.:1.;
            // Retain the physical asphalt datum and its numbered approach
            // markings. The inset slab ends below the original light strips.
            Address={86.f,192.f,-1.f};
            Add("LandingApron",P+Up*.008,{94./86.,119./192.,1.},FRotator(0,90,0).Quaternion());
            for(int Side:{-1,1}){
                for(int J=-14;J<=14;++J)
                    Add(J%7?"ApronGrate":"ApronInterceptor",P+FVector(54.8*Side,3.*J,.018));
                // Frames return around the original 6 m passenger door. Leave
                // the full clear opening and every approach lamp visible.
                const FVector Door=P+FVector(0,-Sign*48.15,0.);
                Box("FacadeTeal",Door+FVector(Side*31.6,0,4.15),{54.6,.48,8.3});
                Box("FacadeIvory",Door+FVector(Side*31.6,0,.46),{54.6,.72,.92});
                Box("FacadeOxide",Door+FVector(Side*3.72,0,3.),{1.12,1.16,6.});
                for(int K=0;K<9;++K){
                    const FVector Bay=Door+FVector(Side*(5.3+K*6.16),Sign*.32,4.33);
                    Box("FacadeOxide",Bay,{.37,.31,7.98});
                    Box("FacadeSteel",Bay+FVector(.24,0.,0.),{.15,.33,7.8});
                }
                const FVector Back=P+FVector(Side*59.96,0.,0.);
                for(int J=0;J<5;++J){
                    Box("FacadeTeal",Back+FVector(0,0,12.+J*23.6),{.55,96.,21.4});
                    Box("FacadeIvory",Back+FVector(0,0,22.9+J*23.6),{1.06,96.,1.36});
                }
                for(int J=-3;J<=3;++J)
                    Box("FacadeOxide",Back+FVector(-Side*.53,13.1*J,59.6),{.94,1.05,119.2});
            }
            Box("FacadeIvory",P+FVector(0.,-Sign*47.88,8.86),{119.6,1.35,1.15});
            Box("FacadeTeal",P+FVector(0.,-Sign*46.92,5.58),{12.3,3.8,.73});
            Box("FacadeIvory",P+FVector(0.,-Sign*46.92,5.98),{12.9,4.08,.26});
            Box("FacadeOchre",P+FVector(0.,-Sign*45.05,5.58),{10.7,.17,.22});
            // The passenger spine is a full hangar-height service wall. Deep
            // lintels, paired reveals and intake louvers frame its window rows.
            const FVector Spine=P-FVector(0.,Sign*48.,0.);
            for(int Row=0;Row<6;++Row){
                const double Z=9.4+Row*18.;
                Box("FacadeSteel",Spine+Up*(Z+1.5),{119.7,1.1,2.75});
                Box("FacadeIvory",Spine+FVector(0.,Sign*.54,Z+2.87),{119.9,1.34,.68});
                Box("FacadeTeal",Spine+Up*(Z+15.55),{119.65,1.18,4.36});
                for(int Slat=0;Slat<4;++Slat)
                    Box("FacadeSteel",Spine+FVector(0.,Sign*.62,Z+14.+Slat*.8),{119.6,.35,.22});
            }
            for(int I=-5;I<=5;++I){
                if(!I)continue;
                const double X=I*11.67;
                Box("FacadeOxide",Spine+FVector(X,Sign*.63,63.9),{1.14,1.32,109.});
                Box("FacadeIvory",Spine+FVector(X,Sign*1.29,63.9),{.34,.21,109.});
            }
            for(double Hand:{-1.,1.}){
                const FVector Mullion=Spine+FVector(Hand*5.38,Sign*.57,63.9);
                Box("FacadeStone",Mullion,{1.16,1.56,109.});
                Box("FacadeOxide",Mullion+FVector(Hand*.58,Sign*.36,0.),{.28,1.43,109.});
            }
            for(int Hand:{-1,1}){
                const FVector Kiosk=P+FVector(38.*Hand,Sign*39.,.012);
                const FQuat Facing=FRotator(0,Sign>0.?0.:180.,0.).Quaternion();
                Add(Hand<0?"CoreReceiver":"ShoreService",Kiosk,FVector::OneVector,Facing);
                Box("DistrictCollision",Kiosk+Up*(Hand<0?1.56:1.),Hand<0?FVector(5.1,2.35,3.12):FVector(2.7,1.3,2.));
            }
            auto Elevation=[&](FVector Origin,FVector Out,double Span){
                const FVector Axis=Up.Cross(Out);
                const double Yaw=Axis.Rotation().Yaw;
                auto Panel=[&](FName Name,double Along,double Offset,double Z,double Width,double Thick,double H){
                    Box(Name,Origin+Axis*Along+Out*Offset+Up*Z,{Width,Thick,H},Yaw);
                };
                Panel("FacadeTeal",0,.48,59.8,Span,1.,119.6);
                Panel("FacadeStone",0,1.48,4.,Span,2.1,8.);
                for(int Floor=0;Floor<6;++Floor){
                    const double Datum=8.7+Floor*18.;
                    Panel("FacadeIvory",0,1.36,Datum,Span,2.36,1.58);
                    Panel("FacadeSteel",0,1.16,Datum+2.6,Span,1.6,2.2);
                    Panel("FacadeOxide",0,1.7,Datum+14.2,Span,2.18,4.2);
                    for(int K=-6;K<=6;++K){
                        const double A=K*(Span/13.);
                        Panel("FacadeSteel",A,1.24,Datum+7.6,.65,1.22,8.6);
                        Panel("FacadeIvory",A,1.91,Datum+7.6,.17,.17,8.5);
                    }
                }
                for(int K=-2;K<=2;++K){
                    const double A=K*Span*.194;
                    Panel("FacadeOxide",A,2.8,62.,5.62,2.6,112.);
                    Panel("FacadeIvory",A,4.26,62.,1.28,1.3,113.);
                    Panel("FacadeSteel",A+1.75,4.05,63.,.85,.88,96.);
                }
                Panel("FacadeIvory",0,1.78,118.45,Span,4.9,2.92);
                Panel("FacadeSteel",0,1.83,115.8,Span,4.16,1.3);
                Panel("FacadeOchre",0,4.47,118.41,Span*.74,.62,.42);
            };
            Elevation(P+FVector(0,Sign*49.,0.),{0,Sign,0},122.);
            if(Index%3!=1){
                const double End=Index%3==0?-1.:1.;
                Elevation(P+FVector(End*61.,0.,0.),{End,0,0},98.);
            }
            // A light-coloured lintel and oxide workshop doors break up the
            // inner blind wall opposite the concourse. No panel crosses a pad.
            for(int K=-3;K<=3;++K){
                const FVector J=P+FVector(K*16.75,Sign*47.94,0.);
                Box("FacadeTeal",J+Up*54.,{16.6,.60,106.});
                Box("FacadeOxide",J+FVector(7.96,-Sign*.45,59.5),{1.24,1.,119.});
                for(double H:{10.,33.,56.,79.,102.})
                    Box("FacadeIvory",J+FVector(0.,-Sign*.39,H),{16.8,.75,1.33});
            }
        }
        // Maintenance bays, gatehouses and a row of serviced stands beyond
        // the two playable wings. They are scenery, not selectable hangars.
        for(int K=-1;K<=1;++K){
            const double E=Mid.X+K*145.;
            const FVector Apron=Footing(E,Mid.Y+211.,144.7,173.);
            const FVector Shop=Apron+FVector(0.,49.,0.);
            Add("MaintenanceHangar",Shop);
            Add("HangarGuide",Shop+Up*.13);
            for(double Side:{-1.,1.}){
                Address={54.f,50.f,float(1+Wing*6+(K+1)*2+(Side>0.?1:0))};
                const FVector Stand=Apron+FVector(Side*33.,-30.,.015);
                Add("SurveyStand",Stand);
                Add("ShoreService",Stand+FVector(Side*24.,20.,.01));
            }
        }
        { // Keep the apron between the two wings clear for the passenger terminal.
            const int End=Wing?1:-1;
            const FVector Base=Footing(Mid.X+End*213.,Mid.Y,34.,218.);
            for(int I=-3;I<=3;++I){
                const FVector Gate=Base+FVector(0,I*30.,0.);
                Add("SatellitePier",Gate);
                Box("DistrictCollision",Gate+Up*8.,{24.,24.,16.});
            }
        }
    }
}
}
