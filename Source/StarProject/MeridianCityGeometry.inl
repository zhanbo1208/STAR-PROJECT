// Each module has a nearby local origin. The hall is fixed to the axle; the
// platforms, coach and yard are authored in their own rotating deck frames.
// Meridian's interstellar transport MYS-04, measured along the construction
// berth in metres. The midships port side is deliberately open at frames 6–9.
void AssemblyShip(FBuilder& M)
{
    // The ribbed pressure hull, open decks and power lines are authored in SM_GinkgoLiner.
    // Four independent assembly portals leave space beside the observation deck.
    for(double Y:{-50.,-12.,10.,48.}) {
        for(double X:{-16.4,16.4}) {
            M.Beam({X,Y,-5.2},{X,Y,20.6},.82,.89,Ochre);
            M.Beam({X,Y-3.1,-4.8},{X,Y,2.7},.51,.59,Blue);
            M.Box({X,Y,-5.24},{2.9,6.8,.62},Slate);
            M.Box({X,Y,15.1},{.95,.97,.65},Ivory,Lamps);
        }
        M.Beam({-16.4,Y,20.6},{16.4,Y,20.6},1.18,1.4,Gold);
        for(double X=-14.;X<14.;X+=4.)M.Beam({X,Y,19.4},{X+3.1,Y,20.45},.19,.22,Slate);
    }
    for(double X:{-14.8,14.8}) {
        M.Beam({X,-55.,-.1},{X,52.,-.1},2.9,.34,Pale);
        for(double Y=-53.;Y<52.;Y+=5.5)M.Beam({X-1.3,Y,0},{X-1.3,Y,1.17},.10,.10,Ochre);
        M.Beam({X-1.3,-54.,1.17},{X-1.3,51.,1.17},.11,.12,Gold);
    }
    for(double Y:{-39.,-36.,-33.})for(double X:{-12.8,-10.5})
        M.Box({X,Y,-3.8},{1.63,2.45,1.55},X<-12?Blue:Ivory);
    M.Beam({-11.,13.,2.2},{-5.,13.,2.2},3.2,.62,Ochre);
}


void CityModule(FBuilder& M,MeridianCity::EModule Kind)
{
    using enum MeridianCity::EModule;
    M.TileMetres=3.2;
    const FLinearColor Green(.10,.32,.27), Cream(.72,.72,.61), Plum(.39,.15,.12), Dark(.08,.115,.125);
    auto Box=[&](FVector P,FVector D,FLinearColor C,ELayer L=Shell){M.Box(P,D,C,L);};
    auto Post=[&](double X,double Y,double H,FLinearColor C) {Box({X,Y,H*.5},{.32,.40,H},C);};
    for(const auto& Light:MeridianCity::LivingLights)if(Light.Site==Kind) {
        const auto P=Light.At;
        const bool Narrow=Light.Kind!=MeridianCity::ELight::Lantern;
        const double W=Light.Width,D=Narrow?.34:.78;
        Box(P+FVector(0,0,.13),{D+.18,W+.18,.20},Dark);
        Box(P,{D,W,.058},Ivory,Light.Kind==MeridianCity::ELight::Garden?Lamps:AmberLamps);
        if(Kind==Court){
            M.Beam(P+FVector(0,0,.23),{P.X,P.Y,4.20},.07,.07,Iron);
            M.Beam({P.X,P.Y,4.20},{P.X,P.Y<0.?-8.:16.,4.20},.095,.13,Green);
        }else if(Kind==Park || Light.Kind==MeridianCity::ELight::Terrace) {
            const double X=P.X-.74;
            Box({X,P.Y,.12},{.48,.48,.24},Green);
            Box({X,P.Y,(P.Z+.22)*.5},{.13,.16,P.Z+.22},Green);
            Box({P.X-.34,P.Y,P.Z+.23},{.84,.14,.10},Green);
        }
    }
    switch(Kind) {
    case Central: {
        Box({6.98,2.12,3.18},{.93,.09,.11},Iron);
        Box({12.82,2.95,2.68},{.31,.08,.11},Iron);
        Box({31.6,6.2,-.24},{48.4,32.4,.48},Slate);
        Box({10.,0.,3.50},{5.4,3.8,.24},Blue);
        for(double Y:{-1.9,1.9})Box({10.,Y,1.75},{5.30,.18,3.50},Cream);
        for(double Y:{-9.95,22.35}) Box({34.1,Y,7.6},{43.3,.28,15.2},Blue);
        Box({55.8,6.2,7.6},{.35,32.5,15.2},Blue);
        for(auto Span:{FVector2D(-10.,-1.86),FVector2D(1.86,22.4)})Box({12.55,(Span.X+Span.Y)*.5,7.6},{.27,Span.Y-Span.X,15.2},Cream);
        Box({12.55,0,9.5},{.27,3.76,11.48},Cream);
        Box({34.1,6.2,15.35},{43.6,32.6,.42},Slate);
        for(double Y:{-7.8,20.2}) {
            Box({34.1,Y,5.7},{43.3,4.2,.4},Pale);
            Box({34.1,Y,10.4},{43.3,4.2,.32},Blue);
            for(double X:{17.,26.,35.,44.,52.})Post(X,Y,15.1,Cream);
        }
        Box({34.5,6.,.43},{7.5,6.2,.86},Green);
        Box({34.5,6.,.94},{7.2,5.95,.16},Cream);
        for(int I=0;I<48;++I) {
            const double A=I*UE_DOUBLE_PI/24.,B=(I+1)*UE_DOUBLE_PI/24.;
            auto Ring=[&](double T,double R,double Z){return FVector(34.5+FMath::Cos(T)*R,6.+FMath::Sin(T)*R,Z);};
            M.Face(Shell,Dark,{34.5,6.,1.05},Ring(A,2.79,1.05),Ring(B,2.79,1.05),{34.5,6.,1.05},true);
            M.Beam(Ring(A,2.80,1.08),Ring(B,2.80,1.08),.055,.045,I%4?Green:Gold,I%4?Shell:AmberLamps);
        }
        for(double Y:{-1.32,1.32})Box({22.2,Y,.032},{18.,.105,.042},Cyan,Lamps);
        for(double Y:{2.1,9.8})M.Beam({37.,Y,7.45},{37.,Y,14.83},.09,.09,Iron);
        M.Beam({37.,2.1,7.32},{37.,9.8,7.32},.15,.12,Green);
        for(double Y:{-5.72,18.05})for(double Height:{5.88,10.55}) {
            for(double X=14.;X<55.;X+=3.4)Box({X,Y,Height+.62},{.12,.12,1.24},Green);
            M.Beam({13.,Y,Height+1.20},{55.5,Y,Height+1.20},.14,.13,Gold);
            M.Beam({13.,Y,Height+.57},{55.5,Y,Height+.57},.08,.09,Blue);
        }
        for(double X:{16.,23.5,31.,38.5,46.,53.5}) {
            for(double Y:{-9.5,21.9}){
                Box({X,Y,7.6},{.55,.65,15.2},Cream);
                Box({X,Y+(Y<0?.37:-.37),12.2},{.19,.08,4.9},Ivory,Lamps);
            }
            M.Beam({X,-9.5,14.95},{X,21.9,14.95},.49,.48,Green);
            Box({X,6.2,14.65},{.27,15.,.08},Ivory,Lamps);
        }
        // Open stairs against the far wall join both occupied gallery levels.
        for(int Level=0;Level<2;++Level) {
            const double Rise=Level?4.72:5.90,StartZ=Level?5.90:0.;
            const int Count=FMath::CeilToInt(Rise/.17);
            for(int I=0;I<Count;++I){
                const double H=Rise*(I+1)/Count;
                const double Y=Level?18.-(I+.5)*.32:-5.4+(I+.5)*.32;
                Box({51.9,Y,StartZ+H-.11},{2.65,.34,.22},Cream);
            }
            const double Y0=Level?18.:-5.4,Y1=Y0+(Level?-1.:1.)*Count*.32;
            for(double X:{50.60,53.20})M.Beam({X,Y0,StartZ+1.05},{X,Y1,StartZ+Rise+1.05},.1,.12,Green);
            const double End=Level?-5.75:18.3;
            Box({51.9,(Y1+End)*.5,StartZ+Rise-.13},{2.72,FMath::Abs(Y1-End)+.36,.26},Cream);
        }
        Box({23.55,-4.35,1.82},{.23,6.20,3.04},Green);
        for(double Y:{-6.71,-1.99})Box({23.55,Y,.16},{.43,.62,.32},Green);
        Box({23.40,-4.35,1.83},{.06,5.94,2.76},Dark);
        for(int I=0;I<7;++I) {
            const FVector P(23.33,-6.84+I*.82,1.73);
            if(I<6)Box(P+FVector(0,.41,0),{.04,.78,.045},I<4?Ivory:Gold,I<4?Lamps:AmberLamps);
            Box(P,{.065,.13,.17},Ivory,Lamps);
        }
        break;
    }
    case Court:
        Box({91.3,18.10,1.49},{.14,.14,2.98},Green);
        Box({91.3,18.10,.10},{.46,.43,.20},Iron);
        for(double Y:{-8.,16.}) {
            Box({65.,Y,4.16},{27.,1.1,.30},Cream);
            for(double X:{52.,65.,78.})Post(X,Y,4.2,Green);
        }
        M.Beam({78.19,-8.,4.1},{78.19,-4.52,4.1},.12,.14,Green);
        for(double Y:{-6.42,-4.54})M.Beam({78.19,Y,4.10},{78.19,Y,3.55},.065,.08,Iron);
        Box({64.,6.8,.90},{6.4,1.65,.15},Cream);
        for(double X:{61.35,66.65})Box({X,6.8,.42},{.23,1.17,.84},Green);
        break;
    case Park:
        // Bolt the garden directory to the back of a floor-mounted stanchion.
        Box({97.,4.99,1.42},{.14,.14,2.84},Green);
        Box({97.,4.99,.075},{.48,.40,.15},Iron);
        for(double Y:{-15.,11.})Box({MeridianCity::PlanterX,Y,.32},{3.35,3.2,.64},Green);
        Box({MeridianCity::IrrigationX,7.6,.62},{2.5,1.2,1.24},Blue);break;
    case WestSills: {
        // The platform datum sits 19 cm below the carriage deck. Give each
        // entrance a physical bevel up to the sill, including the sliding gap.
        using namespace GinkgoStreet;
        for(double CarY:{FirstCarY,SecondCarY})for(double D:{-DoorOffset,DoorOffset}) {
            const double Y=CarY+D;
            const FVector A(SillStart,Y,0.),B(SillEnd,Y,SillHeight),W(0.,.996,0.);
            M.Face(Shell,Slate,A-W,B-W,B+W,A+W);
            const FVector Edge(.024,0.,0.);
            M.Face(Shell,Slate,B-W,B-W+Edge,B+W+Edge,B+W);
            for(double S:{-1.,1.}) {
                FVector L(0,S*.913,.004);
                M.Beam(A+L,B+L,.053,.008,Gold,AmberLamps);
            }
            for(int J=1;J<7;++J) {
                FVector Bar=FMath::Lerp(A,B,J/7.)+FVector(0,0,.004);
                M.Beam(Bar-W*.851,Bar+W*.851,.021,.009,J==6?Ivory:Iron,J==6?Lamps:Trim,FVector::ZAxisVector,true);
            }
        }
        break;
    }
    case TransferRamp: {
        // Crossline A's south side passage rises from the west line datum.
        // Keep the reduced floor collision continuous across the two landings.
        namespace Link=GinkgoExchange;
        constexpr double X=Link::X,H=Link::Half;
        const auto& Turn=Link::Bend();
        const double Left=X-H,Right=X+H;
        const double Start=Turn.Y-H,Low=Link::Bottom();
        Box({X,Start-.095,Turn.Z+1.62},{2*H+.36,.19,3.61},Green);
        Box({X+H+.09,Turn.Y,Turn.Z+1.62},{.18,2*H,3.61},Green);
        Box({X+H-.008,Turn.Y,Turn.Z+1.1},{.025,2.9,.072},Gold,AmberLamps);
        for(double S:{-1.,1.})
            Box({X+H-.01,Turn.Y+1.4*S,Turn.Z+1.67},{.03,.043,2.89},Ivory,Lamps);
        auto Section=[&](double A,double B) {
            const double U=Link::Floor(A),V=Link::Floor(B);
            auto Ribbon=[&](double L,double R,double Z,FLinearColor C,ELayer Layer) {
                M.Face(Layer,C,{L,A,U+Z},{R,A,U+Z},{R,B,V+Z},{L,B,V+Z});
            };
            Ribbon(Left,Right,0.,Slate,Shell);
            Ribbon(Right,Left,-.19,Blue,Shell);
            Ribbon(Right,Left,3.23,Blue,Shell);
            Ribbon(Left,Right,3.39,Green,Shell);
            for(double S:{-1.,1.}) {
                if(S<0 && A==Start)continue; // gallery throat
                const double Edge=X+H*S;
                auto Wall=[&](double Side,double D,FLinearColor C) {
                    const double T=Edge+S*D;
                    M.Face(Shell,C,{T,A,U+1.60+Side*1.80},{T,B,V+1.60+Side*1.80},
                        {T,B,V+1.60-Side*1.80},{T,A,U+1.60-Side*1.80});
                };
                Wall(S,0.,Pale);Wall(-S,.18,Green);
                auto Strip=[&](double Offset,double Z,double W,double D,FLinearColor C,ELayer Layer) {
                    const double T=Edge-S*Offset;
                    M.Beam({T,A,U+Z},{T,B,V+Z},W,D,C,Layer,FVector::ZAxisVector,true);
                };
                Strip(.05,.45,.115,.9,Green,Trim);
                Strip(.16,.95,.086,.092,Ochre,Shell);
                Strip(.115,.18,.03,.041,Ivory,AmberLamps);
                Strip(.12,3.06,.28,.32,Green,Trim);
                Strip(.29,3.,.06,.068,Ivory,Lamps);
            }
            Ribbon(X-.23,X-.14,.009,Gold,AmberLamps);
            Ribbon(X+.14,X+.23,.009,Cyan,Lamps);
        };
        Section(Start,Turn.Y+H);Section(Turn.Y+H,Low);Section(Low,Link::Top);Section(Link::Top,Link::Lip);
        for(int I=0;I<9;++I) {
            const double Y=FMath::Lerp(Low,Link::Top,I/8.),Z=Link::Floor(Y);
            for(double S:{-1.,1.}) {
                Box({X+S*1.56,Y,Z+1.97},{.13,.126,2.18},Green,Trim);
                Box({X+S*1.474,Y,Z+2.03},{.05,.075,1.42},Gold,AmberLamps);
            }
            Box({X,Y,Z+3.16},{3.,.24,.14},Green,Trim);
            Box({X,Y,Z+3.074},{1.63,.076,.04},Ivory,Lamps);
        }
        break;
    }
    case GardenPlatform:
    case Platform:
        // Coach coordinates; the negative X edge is inside the pressure hull.
        Box({-7.05,0.,-.18},{9.78,4.65,.36},Slate);
        Box({-7.05,0.,3.70},{9.8,4.65,.23},Blue);
        for(double Y:{-2.29,2.29}) {
            if(Y>0.) {
                // Continuous screen between the sliding leaves and the new platform wing.
                Box({-2.38,1.86,1.69},{.12,.91,3.38},Green);
                continue;
            }
            if(Kind==GardenPlatform && Y<0.) {
                for(auto Ends:{FVector2D(-11.95,GinkgoExchange::X-GinkgoExchange::Half),
                               FVector2D(GinkgoExchange::X+GinkgoExchange::Half,-2.15)})
                    Box({(Ends.X+Ends.Y)/2.,Y,.48},{Ends.Y-Ends.X,.14,.96},Green);
            }else Box({-7.05,Y,.48},{9.8,.14,.96},Green);
            for(double X:{-10.7,-6.5,-2.45})Post(X,Y,3.7,Cream);
        }
        if(Kind==GardenPlatform) {
            for(double S:{-1.,1.}){
                Box({GinkgoExchange::X+S*1.59,-2.29,1.77},{.109,.22,3.54},Green);
                Box({GinkgoExchange::X+S*1.59,-2.163,1.77},{.055,.035,2.89},Gold,AmberLamps);
            }
            Box({GinkgoExchange::X,-1.165,.009},{.09,2.32,.018},Gold,AmberLamps);
            Box({-6.,0.,.009},{5.1,.09,.018},Gold,AmberLamps);
        }
        Box({-2.33,0,.015},{.26,4.22,.028},Ochre,Trim);
        Box({-6.6,1.94,1.18},{.65,.22,1.37},Blue);
        Box({-6.6,1.80,1.36},{.35,.055,.26},Gold,AmberLamps);break;
    case Train:
        Box({0,0,-.16},{4.34,13.8,.32},Green);
        Box({0,0,3.08},{4.34,13.8,.24},Blue);
        for(double X:{-2.13,2.13}) {
            for(auto Span:{FVector2D(-6.85,-1.38),FVector2D(1.38,6.85)}) {
                const double Y=(Span.X+Span.Y)*.5;
                Box({X,Y,.38},{.14,Span.Y-Span.X,.76},Green);
                Box({X,Y,2.81},{.14,Span.Y-Span.X,.33},Pale);
                for(double J:{Span.X,Span.Y})Post(X,J,3.0,Blue);
            }
        }
        Box({2.13,0,1.5},{.16,2.8,3.0},Cream);
        Box({1.98,0,1.45},{.18,.86,.55},Blue);
        Box({1.87,0,1.43},{.045,.59,.28},Gold,AmberLamps);
        for(double Y:{-6.76,6.76}) {
            Box({0,Y,.60},{4.25,.25,1.2},Green);
            Box({0,Y,2.76},{4.25,.25,.46},Pale);
        }
        for(double Y:{-4.5,4.5})Box({1.31,Y,.49},{.83,3.3,.48},Green);
        break;
    case Leaf:
        Box({0,0,1.42},{.095,1.40,2.84},Pale);
        Box({-.054,0,1.5},{.018,1.17,.78},Blue,Trim);
        Box({0,0,.26},{.103,1.4,.19},Ochre,Trim);break;
    case Market:
        // The market directory spans the public aisle on a bracket from the receiving hall.
        Box({93.96,-26.75,3.94},{5.28,.15,.16},Ochre);
        M.Beam({91.43,-26.75,5.21},{94.62,-26.75,3.98},.14,.15,Green);
        for(double X:{92.75,95.55})Box({X,-26.75,3.77},{.075,.085,.33},Iron);
        // The workshops, dining room and pipe galleries are part of SM_KilnMarket.
        // At 43 m along this tangent the curved deck is already about 0.48 m higher.
        Box({100.6,43.12,1.27},{1.14,1.55,.16},Cream);
        Box({100.6,43.12,.823},{.25,.57,.735},Green);
        Box({100.6,43.12,.491},{.59,.81,.095},Iron);
        break;
    case Yard:
        for(double Y:{-.85,.85})Box({111.05,Y,3.78},{.075,.08,1.31},Iron);
        Box({174.95,1.75,3.60},{.08,.08,1.60},Iron);
        Box({110.54,-18.3,1.44},{.09,.10,.65},Green);
        Box({179.86,12.,1.44},{.09,.10,.65},Ochre);
        Box({142.1,0,-.22},{76.,4.0,.44},Slate);
        Box({113.,-17.,-.22},{5.,36.,.44},Slate);
        Box({113.,-33.,-.22},{12.,7.,.44},Slate);
        Box({177.,8.,-.22},{6.,19.,.44},Slate);
        for(double Y:{-1.95,1.95})for(double X:{109.,122.,140.,158.,175.})Post(X,Y,4.4,Blue);
        Box({142.1,0,4.5},{76.,4.35,.22},Blue);
        Box({113,-36.4,.57},{12.,.14,1.14},Green);
        for(double S:{-1.,1.})Box({113.+S*4.2,-29.6,.57},{3.6,.14,1.14},Green);
        Box({179.95,9.5,.56},{.14,17.,1.12},Ochre);
        for(double X:{120.,132.,150.,168.}) {
            Box({X,0,4.31},{3.,.18,.06},Ivory,Lamps);
            Box({X,-2.18,1.08},{4.2,.13,2.16},Green);
            Box({X,-2.20,2.23},{4.5,.21,.10},Gold,AmberLamps);
        }
        for(double X:{110.52,115.48})Box({X,-17.,1.12},{.1,32.,.12},Green);
        for(double Y:{-28.,-20.,-12.,-4.})for(double X:{110.53,115.47})Post(X,Y,1.12,Green);
        break;
    case Hull: AssemblyShip(M);break;
    case Hoist:
        Box({0,0,0},{2.70,2.30,1.15},Blue);
        for(double S:{-1.,1.}){
            M.Beam({S*.89,0,-.32},{S*.89,0,-7.2},.10,.10,Iron);
            M.Beam({S*.89,0,-7.2},{S*2.7,0,-9.8},.085,.085,Gold);
        }
        M.Beam({-2.9,0,-9.85},{2.9,0,-9.85},1.12,.61,Pale);
        M.Beam({-2.7,0,-9.95},{-2.05,0,-11.35},.39,1.02,Blue);
        M.Beam({2.7,0,-9.95},{2.05,0,-11.35},.39,1.02,Blue);
        Box({0,0,-.61},{1.28,.83,.10},Gold,AmberLamps);
        break;
    case Guideway:
        for(double X:{-1.52,1.52})for(int I=0;I<180;++I) {
            const auto A=MeridianCity::RailFrame(I/180.),B=MeridianCity::RailFrame((I+1)/180.);
            auto Rail=[X](const FTransform& T,double Z){return T.TransformPosition(FVector(X,0,Z)*100.)*.01;};
            M.Beam(Rail(A,-.68),Rail(B,-.68),.34,.46,Blue,Shell,A.GetUnitAxis(EAxis::Z));
            if(X>0 && I%3==0)M.Beam(Rail(A,-.85),A.TransformPosition(FVector(-1.68,0,-.85)*100.)*.01,.30,.35,Gold);
            if(X>0 && I%6==0)M.Beam(Rail(A,-.40),Rail(A,-.33)+A.GetUnitAxis(EAxis::Y)*1.5,.20,.12,Ivory,Lamps);
        }
        break;
    }
}
