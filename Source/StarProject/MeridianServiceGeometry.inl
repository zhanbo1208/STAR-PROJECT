// The primary trusses remain visible across the orbit. Smaller cross-ties,
// hydraulic lines and looms collapse into their own axes in the hull detail bands.
void FBuilder::Loom(FVector A,FVector B,FVector Drop,double Radius,FLinearColor Tint)
{
    // Strain relief at both cable glands. Share a normal at each ring, with
    // the sag lying in the plane of the mounting points and the supplied depth.
    const FVector Span=B-A;
    const FVector Axis=(Span^Drop).GetSafeNormal();
    constexpr int Sides=6;
    constexpr int Steps=6;
    auto Point=[&](double U){return A+Span*U+Drop*(4.*U*(1.-U));};
    auto Normal=[&](double U,int J) {
        const FVector Tangent=(Span+Drop*(4.-8.*U)).GetSafeNormal();
        const double Angle=2.*UE_DOUBLE_PI*J/Sides;
        return Axis*FMath::Cos(Angle)+(Tangent^Axis)*FMath::Sin(Angle);
    };
    for(int I=0;I<Steps;++I) {
        const double U=double(I)/Steps,V=double(I+1)/Steps;
        const FVector P=Point(U),Q=Point(V);
        StartDetail(P,Q,Radius*2.);
        for(int J=0;J<Sides;++J) {
            const FVector N[]={Normal(U,J),Normal(U,J+1),Normal(V,J+1),Normal(V,J)};
            Face(Trim,Tint,P+Radius*N[0],P+Radius*N[1],Q+Radius*N[2],Q+Radius*N[3]);
            for(int K=0;K<4;++K)Batch->Normals[Batch->Normals.Num()-4+K]=N[K];
        }
        Batch=nullptr;
    }
}

void FBuilder::DiscServices()
{
    const FVector Axial=FVector::XAxisVector;
    const FLinearColor Copper(.55f,.235f,.115f);
    for(double Half:{0.,180.}) {
        Region=Half==0.?0:1;
        for(double S:{-1.,1.}) {
            const FVector X=Axial*S;
            // The supply and return cross the seams on alternating upper
            // and lower saddles. Branches pass over the raised valve boxes.
            for(int I=0;I<22;++I) {
                const double A=Half-66.+6.*I;
                const FVector R=Radial(A+3.),T=Radial(A+93.);
                auto P=[&](double Depth,double Radius,double Angle){return Polar(S*Depth,Radius,Angle);};
                auto Lug=[&](double D,double H,double K){return X*D+R*H+T*K;};
                for(int J=0;J<2;++J) {
                    const double H=1511.+J*25.;
                    for(int K=0;K<3;++K) {
                        const double U=A+K*2.;
                        Pipe(P(119,H,U-.05),P(119,H,U+2.05),J?5.3:7.4,J?Copper:Ivory);
                        Pipe(P(119,H,U),P(119,H,U+.22),J?7.7:9.3,Slate);
                    }
                }
                Beam(Lug(108,1490,0),Lug(108,1555,0),17,9,Iron,Trim,X);
                const double Edge=I%2?-1.:1.;
                // A service spine, heat shields and inspection panels break
                // up the broad face without closing the pressure windows at r=1928.
                const double Tip=I%4==2?1898.:I%3==1?1815.:1769.;
                auto Strip=[&](double Depth,double U,double V,double W,double H,FLinearColor C,double Offset) {
                    Beam(Lug(Depth,U,Edge*Offset),Lug(Depth,V,Edge*Offset),W,H,C,Trim,X,true);
                };
                Strip(107.,1550.,Tip,36,9,Iron,59.);
                Strip(116.,1562.,Tip-2.,7,11,Ivory,73.);
                Strip(115.,1561.,Tip-3.,4,9,Gold,43.);
                for(int J=0;J<3;++J) {
                    const double V=(50.+8.*J)*Edge;
                    Pipe(Lug(116,1542,V),Lug(116,Tip,V),2.95,J==0?Copper:J==1?Blue:Pale);
                    Pipe(Lug(116,Tip-2.,V),Lug(100,Tip+8.,V),3.27,Slate);
                }
                for(double H=1580.;H<Tip;H+=59.) {
                    Beam(Lug(121,H,Edge*39),Lug(121,H,Edge*77),5,4,Slate,Trim,X);
                    Beam(Lug(111,H,Edge*40),Lug(111,H+23,Edge*28),5,7,Iron,Trim,X);
                }
                const double BoxH=I%2?1681.:1742.;
                Beam(Lug(116,BoxH-45,-28),Lug(116,BoxH+45,-28),67,23,Slate,Trim,X,true);
                if(I%4!=2) {
                    for(int K=0;K<7;++K) {
                        const double H=BoxH-36+K*12.;
                        Beam(Lug(129,H,-57),Lug(129,H+4.,1.),6,9,K%3==1?Iron:Blue,Trim,X);
                    }
                    Beam(Lug(131,BoxH-43,4.),Lug(131,BoxH+43,4.),4,4,Pale,Trim,X);
                } else {
                    Beam(Lug(130,BoxH-41,-28),Lug(130,BoxH+41,-28),61,10,Pale,Trim,X);
                    for(int K=0;K<3;++K) {
                        const double V=-45.+17.*K;
                        Beam(Lug(136,BoxH-28,V),Lug(136,BoxH+28,V),6,3,Iron,Trim,X);
                    }
                }
                for(int J=0;J<2;++J) {
                    const FVector From=Lug(119,1535,-38.+12.*J);
                    Loom(From,Lug(121,BoxH-35,-44.+14.*J),X*(19.+6.*J)+T*19.,J?1.8:2.6,J?Rubber:Copper);
                }
                if(I%3==1) {
                    const FVector Lower=Lug(111,1254,0.);
                    for(double K:{-1.,1.}) {
                        const FVector Upper=Lug(116,1501,82.*K);
                        Beam(Lower+X*5.,Upper+X*5.,11,15,Pale,Trim,X,true);
                        Pipe(Lower+T*(12.*K)+X*15.,Upper+T*(12.*K)+X*11.,4.6,Gold);
                    }
                    Beam(Lower-T*31.,Lower+T*31.,52.,23.,Iron,Trim,X,true);
                    Beam(Lower-T*24.+X*11.,Lower+T*24.+X*11.,23.,9.,Gold,Trim,X);
                }
                if(I%2==1) {
                    const FVector Rib=Lug(111,1888.,0);
                    Beam(Rib-T*80.,Rib+T*80.,19,14,Iron,Trim,X,true);
                    for(int K=0;K<6;++K) {
                        const FVector C=Rib+X*8.+T*(K*24.-60.);
                        Beam(C-T*9.,C+T*9.,4.7,2.6,K%4?Cyan:Gold,K%4?Lamps:AmberLamps,X,true);
                    }
                }
            }
            // Radial service trusses are keyed to the bridge chords.
            for(double Offset:{-39.,0.,39.}) {
                const double A=Half+Offset;
                const FVector D=Radial(A),T=Radial(A+90.);
                auto Chord=[&](double H,double K){return D*H+T*(31.+.052*(H-635.))*K;};
                for(double K:{-1.,1.}) {
                    Pipe(Chord(638,K)+X*46.,Chord(1126,K)+X*46.,7.,S*K>0?Ivory:Copper);
                    for(int I=0;I<5;++I) {
                        const double H=640.+I*98.;
                        const FVector P=Chord(H,K)+X*46.;
                        Beam(P-X*19.-D*6.,P+X*9.+D*6.,22,9,Slate,Trim,T);
                        Pipe(P-D*5.,P+D*5.,9.,Gold);
                        Loom(P,Chord(H+98,K)+X*46.,X*17.-K*T*11.,2.15,Iron);
                    }
                }
            }
        }
    }

    // Service cassettes follow the broken ring on the fork side. Their two
    // conduit runs stop at a sealed manifold on either side of the open gap.
    for(double Start:{-65.,115.}) {
        Region=Start<0.?0:1;
        for(int I=0;I<13;++I) {
            const double A=Start+10.*I;
            const FVector Out=Radial(A+5.),Tan=Radial(A+95.);
            const FVector P=Out*461.-Axial*322.;
            Beam(P-Tan*36.,P+Tan*36.,49.,8.,I%3==0?Pale:Blue,Trim,Axial,true);
            for(double H:{421.,494.}) {
                for(int J=0;J<3;++J) {
                    const double B=A+J*(10./3.);
                    Pipe(Polar(-328.,H,B-.03),Polar(-328.,H,B+3.37),3.83,H>450.?Gold:Iron);
                }
                Pipe(Polar(-328.,H,A+.1),Polar(-328.,H,A+.77),5.2,Pale);
            }
            for(int J=0;J<6;++J) {
                const FVector Fin=P+Tan*(J*10.-25.)-Axial*5.;
                Beam(Fin-Out*17.,Fin+Out*17.,4.5,4.2,Iron,Trim,Axial);
            }
            if(I%3==1) {
                Loom(P-Out*38.,P+Out*34.,-Axial*14.+Tan*17.,2.5,Copper);
                Beam(P-Tan*29.+Out*52.,P+Tan*29.+Out*52.,8.,6.,Ivory,Lamps,Axial,true);
            }
        }
    }
    // Two thin races, individually bolted bearing shoes and paired drive boxes.
    Region=0;
    for(int I=0;I<32;++I) {
        const double A=I*11.25;
        const FVector R=Radial(A),T=Radial(A+90.);
        for(double S:{-1.,1.}) {
            const FVector X=Axial*S;
            for(double H:{584.,637.}) {
                for(int J=0;J<3;++J) {
                    const double U=A+J*3.75;
                    Pipe(Polar(S*96,H,U-.06),Polar(S*96,H,U+3.81),5.1,H>600?Pale:Copper);
                }
            }
            const FVector Shoe=R*611.+X*94.;
            Beam(Shoe-R*35.,Shoe+R*34.,I%4==0?37.:14.,29,Iron,Trim,X,true);
            Beam(Shoe-R*23.+X*16.,Shoe+R*24.+X*16.,11.,9.,I%4?Blue:Gold,Trim,X);
            if(I%4==0) {
                for(double K:{-1.,1.}) {
                    const FVector Motor=Shoe+T*(K*32.);
                    Beam(Motor-R*38.,Motor+R*29.,21.,32.,Pale,Trim,X,true);
                    Pipe(Motor-R*31.+X*17.,Motor+R*19.+X*17.,5.2,Blue);
                    Loom(Motor+R*23.+X*11.,Shoe+R*18.+X*9.,X*14.+R*5.,1.8,Copper);
                }
            }
        }
        if(I%4==0) {
            const FVector P=Polar(-315,465,A+22.5);
            const FVector D=Radial(A+22.5),Y=Radial(A+112.5);
            if(FMath::Abs(D.Y)>.43) {
                Beam(P-D*46.,P+D*46.,56.,32.,Blue,Trim,Axial,true);
                for(double H:{-25.,0.,25.})Pipe(P+D*H-Axial*17.-Y*28.,P+D*H-Axial*17.+Y*28.,5.,Gold);
            }
        }
    }
}


void FBuilder::SpineServices()
{
    const FVector X=FVector::XAxisVector;
    Region=2;
    // Stay below the axial hall and away from the Dock 01 approach.
    for(double A:{-33.,-57.,-121.,-151.}) {
        const FVector R=Radial(A),T=Radial(A+90.);
        for(int I=0;I<9;++I) {
            const double U=I*132.-430.;
            const FVector P=X*U+R*148.;
            Beam(P-R*41.,P+R*5.,39.,13.,Iron,Trim,T,true);
            for(int K=-1;K<=1;++K) {
                const FVector L=P+T*(K*12.);
                Pipe(L-X*2.,L+X*134.,K==0?6.2:4.3,K==0?Gold:Pale);
                Pipe(L-X*6.,L+X*6.,7.25,Slate);
            }
            Loom(P+T*15.,P+X*132.+T*15.,R*16.+T*7.,2.25,Iron);
        }
    }
    for(double S:{-1.,1.}) {
        const FVector Y=FVector::YAxisVector*S,Z=FVector::ZAxisVector;
        // Feed lines on both fork flanks, with removable combs over the couplings.
        for(int I=0;I<17;++I) {
            const FVector P=X*(-1041.-195.*I)+Y*181.;
            const FVector Crown=P-Y*82.+Z*91.;
            Beam(Crown-X*18.,Crown-X*177.,31.,7.,Iron,Trim,Z,true);
            Pipe(Crown-X*9.+Z*6.,Crown-X*185.+Z*6.,5.,I%4==0?Gold:Pale);
            for(double U:{14.,98.,181.}) {
                const FVector Collar=Crown-X*U+Z*6.;
                Beam(Collar-Y*23.,Collar+Y*23.,9.,13.,Slate,Trim,Z);
            }
            for(int J=0;J<3;++J) {
                const FVector L=P+Z*(J*13.-42.);
                Pipe(L,L-X*195.,J==1?5.8:4.,J==1?Ivory:Iron);
                Pipe(L+X*3.,L-X*8.,J==1?8.:6.,Slate);
            }
            Beam(P-Z*57.,P-Z*4.,15.,19.,Blue,Trim,Y,true);
            Beam(P-X*18.+Z*45.,P-X*169.+Z*45.,6.,9.,I%5?Iron:Ivory,Trim,Y,true);
            Loom(P+Z*33.,P-X*195.+Z*33.,Y*14.-Z*21.,2.45,Slate);
            if(I%3==0) {
                const FVector Head=P+Z*26.-X*111.;
                Beam(Head-X*35.,Head+X*35.,43.,25.,Iron,Trim,Y,true);
                for(int J=-2;J<=2;++J) {
                    const FVector Q=Head+Y*15.+X*(J*13.);
                    Beam(Q-Z*17.,Q+Z*17.,7.,6.,Pale,Trim,Y);
                }
            }
        }
        for(double K:{-1.,1.})for(int Bay=0;Bay<2;++Bay) {
            const FVector W=Z*K;
            const FVector Centre=X*(1320.+730.*Bay)+Y*230.+W*173.;
            for(int I=0;I<6;++I) {
                const double U=-330.+I*110.;
                const FVector P=Centre+U*X+Y*190.;
                const double Sign=I%2==0?1.:-1.;
                Beam(P-W*144.*Sign,P+W*144.*Sign+X*110.,11.,15.,I%3?Blue:Gold,Trim,Y,true);
                Beam(P+Y*7.-W*145.,P+Y*7.+W*145.,7.,8.,Pale,Trim,Y);
                const FVector Q=Centre+X*U+W*143.;
                Beam(Q-Y*183.,Q+Y*183.,13,12,Slate,Trim,W,true);
                for(double H:{-88.,85.}) {
                    const FVector L=Q+Y*H+W*16.;
                    Pipe(L-X, L+111.*X,7.8,H>0?Ivory:Iron);
                    Pipe(L-X*8.,L+X*8.,10.5,Gold);
                    Loom(L+Y*14.,L+Y*14.+X*110.,Y*13.+W*14.,2.7,Iron);
                }
            }
            const FVector Port=Centre+Y*206.;
            for(int J=0;J<2;++J) {
                const FVector L=Port+W*(91.+21.*J);
                Pipe(L-X*332.,L+X*332.,J?8.:5.,J?Ivory:Gold);
                for(int I=-2;I<=2;++I) {
                    const FVector Band=L+X*(I*110.);
                    Pipe(Band-X*5.,Band+X*5.,10.,Slate);
                }
            }
        }
    }
    Region=3;
    for(int I=0;I<4;++I) {
        const FVector D=Radial(25.+90.*I),T=Radial(115.+90.*I),Hub(4990,0,0);
        for(int J=0;J<8;++J) {
            const double H=260.+J*78.;
            const double W=22.+.043*(H-245.);
            const FVector P=Hub+D*H;
            Beam(P-T*W,P+T*W,7.,11.,Slate,Trim,X,true);
            for(double S:{-1.,1.}) {
                const FVector Edge=P+T*W*S;
                Beam(Edge,Edge+D*78.-T*S*(2.*W+3.25),4.,6.,Gold,Trim,X);
                Loom(Edge,Edge+D*78.+T*S*3.35,S*X*11.,1.4,Pale);
            }
        }
    }
}

