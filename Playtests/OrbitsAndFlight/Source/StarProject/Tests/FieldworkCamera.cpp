// Optional calibrated camera and telemetry for the packaged Development game.
// The moving play tests drive input separately. This rig samples exactly the same
// poses on both builds, with real actor assemblies, LOD, streaming and weather.
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "../SurveyMode.h"
#include "../SurveyGeology.h"
#include "Engine/SkeletalMesh.h"
#include "RenderTimer.h"
#include "../SurveyFieldDistrict.h"
#include "../SurveyOrbitalStation.h"
#include "../SurveyPort.h"
#include "../PortFlightOperations.h"
#include "../SurveyRegolith.h"
#include "../SurveyScene.h"
#include "../SurveySettlement.h"
#include "../SurveyShip.h"
#include "../SurveySuit.h"
#include "../SurveyTerrain.h"
#include "../SurveyWorld.h"
#include "../SurveyArt.h"
#include "../QuarryBasaltOutcrop.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ContentStreaming.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/HUD.h"
#include "HAL/PlatformProcess.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "RHIStats.h"
#include "Scalability.h"
#include "UnrealClient.h"
#include "FieldworkClip.h"

namespace
{
struct FFieldworkMark
{
    int32 Route=0;
    FString Name;
    TFunction<void(double)> Pose;
    int32 Frames=48;
    FString Pass;
};

float ReadFloat(const TCHAR* Name)
{
    auto* V=IConsoleManager::Get().FindConsoleVariable(Name);
    return V?V->GetFloat():-1.f;
}
}

// The first shadow-page dispatch precedes the automation controller. A
// command-line probe in a dedicated test process covers that dispatch too.
void FieldworkShadowProbe(UWorld* World)
{
    FString Omit;
    if(!FParse::Value(FCommandLine::Get(),TEXT("FieldStartupShadow="),Omit) ||
        !FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))) return;
    TArray<FString> Groups;
    Omit.ParseIntoArray(Groups,TEXT("+"),true);
    int32 Count=0;
    for(TActorIterator<AActor> It(World);It;++It)
    {
        TInlineComponentArray<UPrimitiveComponent*> Parts(*It);
        for(auto* Part:Parts)
        {
            if(!Part->CastShadow)continue;
            auto* Mesh=Cast<UStaticMeshComponent>(Part);
            const FString Model=Mesh?GetNameSafe(Mesh->GetStaticMesh()):FString();
            const FString Finish=Mesh?GetNameSafe(Mesh->GetMaterial(0)):FString();
            if(Groups.ContainsByPredicate([&](const FString& Group)
            {
                return Group==TEXT("All") || It->GetClass()->GetName()==Group || Part->GetName()==Group ||
                    Part->GetClass()->GetName()==Group || Model==Group || Finish==Group ||
                    (Group==TEXT("Instanced") && Part->IsA<UInstancedStaticMeshComponent>()) ||
                    (Group.StartsWith(TEXT("~")) && (Model.Contains(Group.Mid(1)) || Part->GetName().Contains(Group.Mid(1))));
            }))
            {
                Part->SetCastShadow(false);
                ++Count;
            }
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Shadow first draw: %d isolated for %s"),Count,*Omit);
}

class FFieldworkCamera final : public IAutomationLatentCommand
{
    FAutomationTestBase& Test;
    ASurveyPawn* P;
    APlayerController* PC;
    UWorld* World;
    USurveyScene* Scene;
    ASurveyPort* Port;
    ASurveyShip* Ship;
    ASurveyStar* Star;
    USkyLightComponent* Sky=nullptr;
    APortFlightOperations* Equipment=nullptr;
    TSet<ESurveyBody> EquipmentRecorded;
    ACameraActor* Camera=nullptr;
    UCameraComponent* Lens=nullptr;
    UGameViewportClient* View=nullptr;
    FTransform Apron,Parked,Home;
    FEngineShowFlags OriginalFlags;
    TArray<FFieldworkMark> Marks;
    TArray<TWeakObjectPtr<UStaticMeshComponent>> Exhibits;
    TArray<TWeakObjectPtr<UTexture2D>> InspectionMaps;
    int32 Shot=0,Frame=0,Preroll=0,Index=0;
    int32 FirstRoute=1,LastRoute=18,Timings=144,StillCount=0;
    double LastTime=0.;
    FString Dir,Mode,Encoder,Subset,Set,Data,Trace,Views,Bindings,CurrentStill;
    double Epoch=0.,PressureTravel=0.,ClockFraction=0.,KeyTurn=0.,KeyHeight=-90.;
    bool bSiteReport=false;
    bool bFrameCosts=false;
    bool bCheckDeck=false;
    FString FrameCosts;
    void DeckViews();
    void FleetViews();
    void ReadFleet(APortFlightOperations& Line);
    void ResetFleet();
    FTransform FleetPose;
    double FleetGear=1.,FleetCanopy=1.,FleetAge=10.;
    bool bHaveFleetPose=false;
    float ExposureDelta=0.f, FillScale=1.f, DirectScale=1.f;
    TMap<ULocalLightComponent*,float> FixtureRadii;
    TMap<USpotLightComponent*,TPair<FLinearColor,float>> PortControl;
    UPointLightComponent* Flood=nullptr;
    float FloodRadius=0.f;
    FLinearColor FloodColour;
    TArray<TWeakObjectPtr<ULightComponent>> LightTest;
    FString Energy=TEXT("view,frame,sun_lux,reflected_lux,bounce_key_intensity,bounce_visible,bounce_casts,sun_casts\n");
    float Sharpen=-1.f;
    bool WasHUD=false,bWaiting=false,bFilm=false,bTime=false,bPass=false,bQuick=false;
    FDelegateHandle ShotHandle;
    FFieldworkClip Record;
    TMap<UMeshComponent*,TArray<UMaterialInterface*>> SavedSurfaces;
    TMap<ULightComponent*,FLinearColor> LampColors;
    TArray<TWeakObjectPtr<UPrimitiveComponent>> IsolatedCasters;
    FFieldworkMark& Active(){return Marks[Shot];}
    void Add(int32 Route,const TCHAR* Tag,TFunction<void(double)> Func,int32 Frames=48,const FString& Pass=FString())
    {
        if(Route<FirstRoute || Route>LastRoute)return;
        FString Name=FString::Printf(TEXT("%02d-%s"),Route,Tag);
        if(!Pass.IsEmpty())Name+=TEXT("-")+Pass;
        if(!Subset.IsEmpty())
        {
            TArray<FString> Include;
            Subset.ParseIntoArray(Include,TEXT("+"),true);
            if(!Include.ContainsByPredicate([&](const FString& Key){return Name.Contains(Key);}))return;
        }
        Marks.Add({Route,Name,MoveTemp(Func),Frames,Pass});
    }
    void Plan();
    void StageFleet(bool ActiveNow);
    void ResetExperiment();
    void Experiment(const FString& Pass);
    void Sample(double T);
    void Picture(int32 W,int32 H,const TArray<FColor>& Image);
    void Bind(AActor* Owner,bool bOnlyExhibits=false);
    void ProbeCasters(const TCHAR* Args);
    void SurveyApron();
    void End();
    void Save(const FString& File,const FString& Text)
    {
        if(!FFileHelper::SaveStringToFile(Text,*(Dir/File),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
            Test.AddError(TEXT("Could not write ")+File);
    }
    void Switch(ESurveyBody Body)
    {
        if(P->Station.Attached())P->Station=FStationVisit{};
        P->ApplyReference(Body);
        P->bFlying=false;
        Scene->Seconds=Epoch;
    }
    double Grade(const FTransform& Site,double X,double Y) const
    {
        const FVector Hint=Site.TransformPosition(FVector(X,Y,0.)*100.);
        const FVector Up=SurveySystem::LocalCm(P->BodyFrame,Hint,World).GetSafeNormal();
        return Site.InverseTransformPosition(SurveySystem::WorldCm(P->BodyFrame,
            Up*SurveyTerrain::GroundRadius(Up,P->BodyFrame),World)).Z*.01;
    }
    void Look(const FTransform& Site,FVector Eye,FVector Aim,double Fov,bool bGrade=false)
    {
        if(bGrade)
        {
            Eye.Z+=Grade(Site,Eye.X,Eye.Y);
            Aim.Z+=Grade(Site,Aim.X,Aim.Y);
        }
        const FVector Forward=(Aim-Eye).GetSafeNormal();
        const FVector Up=FMath::Abs(Forward.Z)>.998?FVector::XAxisVector:FVector::ZAxisVector;
        const FVector At=Site.TransformPosition(Eye*100.);
        Camera->SetActorLocationAndRotation(At,Site.GetRotation()*FRotationMatrix::MakeFromXZ(Forward,Up).ToQuat());
        Lens->SetFieldOfView(Fov);
        if(!P->bFlying && !P->Station.Attached())P->SetActorLocation(At);
    }
    void Air(FVector Local,double Speed,double Yaw,double Bank,double Turn,double Pitch,bool Chase);
public:
    FFieldworkCamera(FAutomationTestBase& Check,ASurveyPawn* Pilot,FString Path):
        Test(Check),P(Pilot),PC(CastChecked<APlayerController>(Pilot->GetController())),World(Pilot->GetWorld()),
        Scene(World->GetSubsystem<USurveyScene>()),Port(P->Port),Ship(P->Ship),Star(P->SourceStar),
        OriginalFlags(GEngine->GameViewport->EngineShowFlags),Dir(MoveTemp(Path)){}
    bool Start();
    virtual bool Update() override;
};

void FFieldworkCamera::SurveyApron()
{
    FString At=TEXT("owner,component,asset,x_m,y_m,z_m,bearing,lo_x,lo_y,lo_z,hi_x,hi_y,hi_z,collision,casts\n");
    auto Read=[&](AActor& Owner)
    {
        TInlineComponentArray<UStaticMeshComponent*> Parts(&Owner);
        for(auto* C:Parts)
        {
            const UStaticMesh* Asset=C->GetStaticMesh();
            if(!Asset || C->IsA<UInstancedStaticMeshComponent>() || !C->IsVisible() || C->bHiddenInGame)continue;
            const FTransform T=C->GetComponentTransform().GetRelativeTransform(Apron);
            const FVector O=T.GetLocation()*.01;
            if(O.X>133. || O.X< -613. || FMath::Abs(O.Y)>415.)continue;
            const FBox Extents=Asset->GetBoundingBox().TransformBy(T.ToMatrixWithScale());
            const FVector A=Extents.Min*.01,B=Extents.Max*.01;
            At+=FString::Printf(TEXT("%s,%s,%s,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%d,%d\n"),
                *Owner.GetClass()->GetName(),*C->GetName(),*Asset->GetName(),
                O.X,O.Y,O.Z,T.GetRotation().Rotator().Yaw,A.X,A.Y,A.Z,B.X,B.Y,B.Z,
                int(C->GetCollisionEnabled()),int(C->CastShadow));
        }
    };
    Read(*Port);Read(*Ship);
    Save(TEXT("mounts.csv"),At);
    FString Grid=TEXT("east_m,north_m,rock_m\n");
    for(int32 Y=-400;Y<=400;Y+=4)for(int32 X=-632;X<=140;X+=4)
        Grid+=FString::Printf(TEXT("%d,%d,%.5f\n"),X,Y,Grade(Apron,X,Y));
    Save(TEXT("apron-grade.csv"),Grid);
}

void FFieldworkCamera::ProbeCasters(const TCHAR* Args)
{
    FString Filter;
    FParse::Value(Args,TEXT("FieldNoCast="),Filter);
    if(Filter.IsEmpty() && !FParse::Param(Args,TEXT("FieldCasterSurvey")))return;
    FString Report=TEXT("class,owner,component,asset,instances,extent_x_m,extent_y_m,extent_z_m,isolated\n");
    for(TActorIterator<AActor> It(World);It;++It)
    {
        TInlineComponentArray<UPrimitiveComponent*> Components(*It);
        for(UPrimitiveComponent* C:Components)
        {
            if(!C->CastShadow || !C->IsVisible() || C->bHiddenInGame)continue;
            const UInstancedStaticMeshComponent* Group=Cast<UInstancedStaticMeshComponent>(C);
            const UStaticMeshComponent* Surface=Cast<UStaticMeshComponent>(C);
            const FString Name=Surface?GetNameSafe(Surface->GetStaticMesh()):C->GetClass()->GetName();
            const FString Type=It->GetClass()->GetName();
            const FVector Extent=C->Bounds.BoxExtent*.01;
            const bool Isolate=!Filter.IsEmpty() && (Type.Contains(Filter) || C->GetName().Contains(Filter)
                || Name.Contains(Filter) || (Filter==TEXT("Large") && Extent.GetMax()>1500.)
                || (Filter==TEXT("Instances") && Group));
            if(Isolate){C->SetCastShadow(false);IsolatedCasters.Add(C);}
            Report+=FString::Printf(TEXT("%s,%s,%s,%s,%d,%.2f,%.2f,%.2f,%d\n"),*Type,*It->GetName(),
                *C->GetName(),*Name,Group?Group->GetInstanceCount():1,Extent.X,Extent.Y,Extent.Z,int32(Isolate));
        }
    }
    UE_LOG(LogTemp,Display,TEXT("Caster inspection: %d isolated for %s"),IsolatedCasters.Num(),*Filter);
    Save(TEXT("casters.csv"),Report);
}

void FFieldworkCamera::Bind(AActor* Owner,bool bOnlyExhibits)
{
    if(!Owner)return;
    if(!bOnlyExhibits)
    {
        TInlineComponentArray<USurveySuit*> People(Owner);
        for(auto* Part:People)
        {
            auto* Mesh=Cast<USkeletalMesh>(Part->GetSkinnedAsset());
            if(!Mesh)continue;
            const auto& Materials=Mesh->GetMaterials();
            for(int32 I=0;I<Part->GetNumMaterials() && Materials.IsValidIndex(I);++I)
            {
                UMaterialInterface* M=Part->GetMaterial(I);
                TArray<UTexture*> Textures;
                if(M)M->GetUsedTextures(Textures);
                TArray<FString> Maps;
                for(UTexture* T:Textures) if(IsValid(T))Maps.AddUnique(T->GetName());
                Maps.Sort();
                Bindings+=FString::Printf(TEXT("%s,%s,%d,%d,%s,%d,%s,%s,%s,%s\n"),*Owner->GetName(),*Part->GetName(),
                    int32(Part->IsVisible() && !Part->bHiddenInGame),int32(Part->GetCollisionEnabled()),*Mesh->GetPathName(),I,
                    *Materials[I].MaterialSlotName.ToString(),*GetPathNameSafe(Materials[I].MaterialInterface.Get()),
                    *GetPathNameSafe(M),*FString::Join(Maps,TEXT("|")));
            }
        }
    }
    TInlineComponentArray<UStaticMeshComponent*> Parts(Owner);
    for(auto* Part:Parts)
    {
        if(bOnlyExhibits && !Exhibits.ContainsByPredicate([Part](const auto& Weak){return Weak.Get()==Part;}))continue;
        UStaticMesh* Mesh=Part->GetStaticMesh();
        if(!Mesh)continue;
        for(int32 I=0;I<Part->GetNumMaterials();++I)
        {
            UMaterialInterface* M=Part->GetMaterial(I);
            TArray<UTexture*> Textures;
            if(M)M->GetUsedTextures(Textures);
            FString Used;
            for(auto* Texture:Textures)if(auto* T=Cast<UTexture2D>(Texture))
            {
                if(!Used.IsEmpty())Used+=TEXT("|");
                Used+=T->GetName();
                if(T->GetName().StartsWith(TEXT("T_FS_")) || T->GetName().StartsWith(TEXT("T_FW_")))
                    InspectionMaps.AddUnique(T);
            }
            Bindings+=FString::Printf(TEXT("%s,%s,%d,%d,%s,%d,%s,%s,%s,%s\n"),*Owner->GetName(),*Part->GetName(),
                int32(Part->IsVisible() && !Part->bHiddenInGame),int32(Part->GetCollisionEnabled()),*Mesh->GetPathName(),I,
                Mesh->GetStaticMaterials().IsValidIndex(I)?*Mesh->GetStaticMaterials()[I].MaterialSlotName.ToString():TEXT(""),
                *GetPathNameSafe(Mesh->GetMaterial(I)),*GetPathNameSafe(M),*Used);
        }
    }
}

bool FFieldworkCamera::Start()
{
    const TCHAR* Args=FCommandLine::Get();
    FParse::Value(Args,TEXT("FieldMode="),Mode);
    FParse::Value(Args,TEXT("FieldEncoder="),Encoder);
    FParse::Value(Args,TEXT("FieldMatch="),Subset);
    FParse::Value(Args,TEXT("FieldStart="),FirstRoute);
    FParse::Value(Args,TEXT("FieldEnd="),LastRoute);
    FParse::Value(Args,TEXT("FieldFrames="),Timings);
    bFilm=Mode==TEXT("Film");
    bTime=Mode==TEXT("Time");
    bPass=Mode==TEXT("Pass");
    bQuick=Mode==TEXT("Scout");
    if(bFilm && !FPaths::FileExists(Encoder)){Test.AddError(TEXT("Supply -FieldEncoder with the local ffmpeg path"));return false;}
    View=GEngine->GameViewport;
    Camera=World->SpawnActor<ACameraActor>();
    Lens=Camera->GetCameraComponent();
    Lens->SetConstraintAspectRatio(false);
    Sky=Star->FindComponentByClass<USkyLightComponent>();
    if(!Test.TestNotNull(TEXT("Skylight available"),Sky))return false;
    auto* Hull=Cast<UStaticMeshComponent>(Ship->GetDefaultSubobjectByName(TEXT("ArticulatedFuselage")));
    if(!Test.TestTrue(TEXT("Visible player ship uses the crew fuselage"),
       Hull && Hull->GetStaticMesh() && Hull->GetStaticMesh()->GetFName()==TEXT("CrewFuselage") && Hull->IsVisible() && !Hull->bHiddenInGame))return false;
    IFileManager::Get().MakeDirectory(*Dir,true);
    ProbeCasters(Args);
    FParse::Value(Args,TEXT("FieldDay="),ClockFraction);
    FParse::Value(Args,TEXT("FieldKeyTurn="),KeyTurn);
    FParse::Value(Args,TEXT("FieldKeyElevation="),KeyHeight);
    bSiteReport=FParse::Param(Args,TEXT("StandInspection"));
    bCheckDeck=FParse::Param(Args,TEXT("DeckInspection"));
    bFrameCosts=bTime && FParse::Param(Args,TEXT("TimingDetail"));
    if(bFrameCosts)FrameCosts=TEXT("view,sample,wall_ms,game_ms,game_idle_ms,render_ms,render_idle_ms,rhi_ms,gpu_ms,frame,triangles,draws\n");
    FParse::Value(Args,TEXT("FieldEVOffset="),ExposureDelta);
    FParse::Value(Args,TEXT("FieldSkyGain="),FillScale);
    FParse::Value(Args,TEXT("FieldKeyGain="),DirectScale);
    float Reach=0.f;
    if(FParse::Value(Args,TEXT("FieldFloodReach="),Reach))
    {
        Flood=Cast<UPointLightComponent>(Ship->GetDefaultSubobjectByName(TEXT("InstrumentFlood")));
        if(!Test.TestNotNull(TEXT("Instrument light available"),Flood))return false;
        FloodRadius=Flood->AttenuationRadius;FloodColour=Flood->GetLightColor();
        Flood->SetAttenuationRadius(Reach);
        Flood->MarkRenderStateDirty();
        if(FParse::Param(Args,TEXT("FieldFloodCool")))
            Flood->SetLightColor(FLinearColor(1.f,.70f,.43f));
        UE_LOG(LogTemp,Display,TEXT("Fieldwork flight deck flood radius %.1f cm colour %s"),
            Reach,*Flood->GetLightColor().ToString());
    }
    if(FParse::Param(Args,TEXT("FieldSingleFlood")))
        for(const TCHAR* Key:{TEXT("StarboardConsoleFlood"),TEXT("PortConsoleFlood")})
            if(auto* Task=Cast<USpotLightComponent>(Ship->GetDefaultSubobjectByName(Key)))
            {
                PortControl.Add(Task,TPair<FLinearColor,float>(Task->GetLightColor(),Task->Intensity));
                Task->SetIntensity(0.f);
            }
    float DeskGain=1.f;
    if(FParse::Value(Args,TEXT("FieldDeskGain="),DeskGain))
    {
        int32 Count=0;
        TInlineComponentArray<USpotLightComponent*> Lamps(P->Exchange.Get());
        for(auto* Lamp:Lamps)
        {
            if(Lamp->GetRelativeLocation().Equals(FVector(0.,142.5,268.5),.01) ||
               FMath::Abs(Lamp->GetRelativeLocation().Z-268.6)<.02)
            {
                PortControl.Add(Lamp,TPair<FLinearColor,float>(Lamp->GetLightColor(),Lamp->Intensity));
                Lamp->SetIntensity(Lamp->Intensity*DeskGain);
                ++Count;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("Fieldwork pendant flux x %.3f on %d sources"),DeskGain,Count);
    }
    float Flux=-1.f;
    const bool Warm=FParse::Param(Args,TEXT("FieldTerminalFilter"));
    if(FParse::Value(Args,TEXT("FieldTerminalFlux="),Flux) || Warm)
    {
        TInlineComponentArray<USpotLightComponent*> Lamps(Port);
        for(auto* Light:Lamps)if(FMath::IsNearlyEqual(Light->GetRelativeLocation().X,3020.,.01))
        {
            PortControl.Add(Light,TPair<FLinearColor,float>(Light->GetLightColor(),Light->Intensity));
            if(Warm)Light->SetLightColor(FLinearColor(1.f,.424f,.127f));
            if(Flux>=0.f)Light->SetIntensity(Flux);
        }
        UE_LOG(LogTemp,Display,TEXT("Fieldwork apron terminal controls: %d filter %d flux %.2f"),PortControl.Num(),int(Warm),Flux);
    }
    float Radius=0.f;
    if(FParse::Value(Args,TEXT("FieldFixtureRadius="),Radius))
    {
        TInlineComponentArray<ULocalLightComponent*> Lamps(P->StationActor.Get());
        for(auto* Source:Lamps)if(Source->GetName().StartsWith(TEXT("GalleryDiffuser")) || Source->GetName().StartsWith(TEXT("GalleryDownlight")))
        {
            FixtureRadii.Add(Source,Source->AttenuationRadius);
            Source->SetAttenuationRadius(Radius);
        }
        UE_LOG(LogTemp,Display,TEXT("Fieldwork diffuser control: %d fixtures to %.1f cm"),FixtureRadii.Num(),Radius);
    }
    FString Omit;
    FParse::Value(Args,TEXT("FieldShadowControl="),Omit);
    if(!Omit.IsEmpty() || FParse::Param(Args,TEXT("FieldLightSurvey")))
    {
        FString Lumens=TEXT("class,owner,name,light,visibility,shadows,power,omitted\n");
        for(TActorIterator<AActor> It(World);It;++It)
        {
            TInlineComponentArray<ULightComponent*> Lights(*It);
            for(auto* Lamp:Lights)
            {
                const bool bLocal=!Lamp->IsA<UDirectionalLightComponent>();
                const bool bOff=Lamp->CastShadows && ((Omit==TEXT("Bounce") && Lamp==Star->Planetshine) ||
                    (Omit==TEXT("Sun") && Lamp==Star->Sunlight) || (Omit==TEXT("Local") && bLocal));
                Lumens+=FString::Printf(TEXT("%s,%s,%s,%s,%d,%d,%.7f,%d\n"),
                    *It->GetClass()->GetName(),*It->GetName(),*Lamp->GetName(),*Lamp->GetClass()->GetName(),
                    int(Lamp->IsVisible()),int(Lamp->CastShadows),Lamp->Intensity,int(bOff));
                if(bOff){Lamp->SetCastShadows(false);LightTest.Add(Lamp);}
            }
        }
        UE_LOG(LogTemp,Display,TEXT("Shadow controls %s: %d"),*Omit,LightTest.Num());
        Save(TEXT("lights.csv"),Lumens);
    }
    if(FParse::Param(Args,TEXT("FieldSurveyGrade")))
    {
        // Grid posts span the city, airport and paths to the eastern quarry.
        // Store geocentric heights. A flat datum must not drain down the curve
        // of the planet into the survey frame's distant corners.
        TArray<float> Relief;
        Relief.Reserve(1025*513);
        for(int32 Y=0;Y<=512;++Y)for(int32 X=0;X<=1024;++X)
        {
            const FVector Radial(SurveyTerrain::MeanRadius,(X-128)*3200.,(Y-256)*3200.);
            Relief.Add(float((SurveyTerrain::GroundRadius(Radial.GetSafeNormal())-SurveyTerrain::MeanRadius)*.01));
        }
        const TArrayView<const uint8> Bytes(reinterpret_cast<const uint8*>(Relief.GetData()),Relief.Num()*sizeof(float));
        Test.TestTrue(TEXT("Meridian 32 m height survey"),FFileHelper::SaveArrayToFile(Bytes,*(Dir/TEXT("grade.f32"))));
    }
    Apron=Port->GetActorTransform();Parked=Ship->GetActorTransform();Home=P->GetActorTransform();
    WasHUD=PC->GetHUD() && PC->GetHUD()->bShowHUD;
    if(PC->GetHUD())PC->GetHUD()->bShowHUD=false;
    P->bCheckpointEnabled=false;
    P->SetActorTickEnabled(false);Ship->SetActorTickEnabled(false);Star->SetActorTickEnabled(false);
    P->Ship->StopFlightBody();P->Ship->StopWalking();
    P->SetActorHiddenInGame(true);
    P->RestoreWeather(FWeatherLog{});
    Scene->Seconds=0.;
    PC->SetViewTarget(Camera);
    const auto& Q=Scalability::GetQualityLevels();
    const auto Size=View->Viewport->GetSizeXY();
    Set=FString::Printf(TEXT("map=%s\nmode=%s\nrhi=%s\ngpu=%s\nsize=%dx%d\nscreen_pcnt=%.1f\nvsync=%.0f\ncap=%.0f\nvsm=%.0f\nvsm_pages=%.0f\nview=%d\naa=%d\nshadows=%d\ngi=%d\nreflections=%d\npost=%d\ntextures=%d\neffects=%d\nfoliage=%d\nshading=%d\npool_mib=%.0f\n"),
        *World->GetMapName(),*Mode,GDynamicRHI->GetName(),*GRHIAdapterName,Size.X,Size.Y,ReadFloat(TEXT("r.ScreenPercentage")),
        ReadFloat(TEXT("r.VSync")),ReadFloat(TEXT("t.MaxFPS")),ReadFloat(TEXT("r.Shadow.Virtual.Enable")),
        ReadFloat(TEXT("r.Shadow.Virtual.MaxPhysicalPages")),Q.ViewDistanceQuality,Q.AntiAliasingQuality,Q.ShadowQuality,Q.GlobalIlluminationQuality,Q.ReflectionQuality,
        Q.PostProcessQuality,Q.TextureQuality,Q.EffectsQuality,Q.FoliageQuality,Q.ShadingQuality,ReadFloat(TEXT("r.Streaming.PoolSize")));
    Bindings=TEXT("actor,component,visible,collision,mesh,slot,name,imported,effective,textures\n");
    Bind(Ship);Bind(Port);Bind(P->Exchange);Bind(P->StationActor);
    for(auto D:P->FieldDistricts)Bind(D);
    Bind(P);Bind(P->Quarry);Bind(P->FlightOps);
    for(TActorIterator<ASurveyGeology> Geology(World);Geology;++Geology)Bind(*Geology);
    for(TActorIterator<AQuarryBasaltOutcrop> Face(World);Face;++Face)Bind(*Face);
    Data=TEXT("route,view,phase,frame,ms,vram_mib,budget_mib,streaming_mib,non_streaming_mib,wanted,draws,triangles\n");
    Views=TEXT("route,view,t,world_x_cm,world_y_cm,world_z_cm,pitch,yaw,roll,hfov,epoch_s,planet,sun_x,sun_y,sun_z,visible_sun,key,sky,bounce,ev_bias,white_k,bloom,pressure_pa,air_k,dust_depth,wind_x,wind_y,wind_z,ship_x_cm,ship_y_cm,ship_z_cm,gear,stair,hatch,main,lift,suit_lod,probe_mm\n");
    Trace=TEXT("view,t,texture,resident,total\n");
    Sharpen=ReadFloat(TEXT("r.Tonemapper.Sharpen"));
    Set+=FString::Printf(TEXT("sharpen=%.4f\n"),Sharpen);
    Save(TEXT("settings.txt"),Set);
    Plan();
    if(Marks.IsEmpty()){Test.AddError(TEXT("No camera marks match this request"));End();return false;}
    if(!bTime)ShotHandle=UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FFieldworkCamera::Picture);
    return true;
}

void FFieldworkCamera::Picture(int32 W,int32 H,const TArray<FColor>& Image)
{
    if(!bWaiting)return;
    bWaiting=false;
    if(!CurrentStill.IsEmpty())
    {
        TArray64<uint8> Bytes;
        FImageView Pixels(Image.GetData(),W,H);
        if(!FImageUtils::CompressImage(Bytes,TEXT("jpg"),Pixels,97) || !FFileHelper::SaveArrayToFile(Bytes,*(Dir/CurrentStill)))
            Test.AddError(TEXT("Unable to store photograph ")+CurrentStill);
        ++StillCount;
        CurrentStill.Reset();
    }
    if(bFilm)
    {
        if(!Record.In && !Record.Begin(Encoder,Dir/(Active().Name+TEXT(".mp4")),W,H))
        {Test.AddError(TEXT("Encoder start failed"));return;}
        if(!Record.Push(Image))Test.AddError(TEXT("Encoder pipe failed"));
    }
}

void FFieldworkCamera::Air(FVector Local,double Speed,double Yaw,double Bank,double Turn,double Pitch,bool Chase)
{
    const FVector Location=Apron.TransformPosition(Local*100.);
    const FVector Up=SurveySystem::LocalCm(P->BodyFrame,Location,World).GetSafeNormal();
    const FVector Heading=Apron.TransformVectorNoScale(FRotator(0.,Yaw,0.).Vector());
    const FQuat Q=FRotationMatrix::MakeFromZX(Up,Heading).ToQuat()*FRotator(0.,0.,Bank).Quaternion();
    P->bFlying=true;
    P->SetActorLocationAndRotation(Location,Q);
    Ship->SetActorLocationAndRotation(Location,Q);
    if(!Ship->Hardware.PilotAboard())Ship->SetPilotAboard(true);
    Ship->Hardware.Restore(0.,0.,false,false);
    Ship->Hardware.SetPower(.59,0.,P->WeatherAt(P->BodyFrame,Location).PressurePa);
    P->Crew.Hatch=0.;Ship->SetHatch(0.);
    P->SystemFlight.VelocityMS=Q.GetForwardVector()*Speed;
    P->PilotLog.bChase=Chase;
    P->PilotLog.Throttle=.59;
    P->FreeLook=FVector2D(Turn,Pitch);
    P->UpdatePilotView(Frame==0?5.:1./24.);
    Camera->SetActorLocationAndRotation(P->Camera->GetComponentLocation(),P->Camera->GetComponentQuat());
    Lens->SetFieldOfView(P->Camera->FieldOfView);
}

void FFieldworkCamera::ResetExperiment()
{
    View->EngineShowFlags=OriginalFlags;
    if(bPass)if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))C->Set(Sharpen,ECVF_SetByCode);
    for(auto& Pair:SavedSurfaces)
        for(int32 I=0;I<Pair.Value.Num();++I)Pair.Key->SetMaterial(I,Pair.Value[I]);
    SavedSurfaces.Reset();
    for(auto& Pair:LampColors)Pair.Key->SetLightColor(Pair.Value);
    LampColors.Reset();
    Star->Planetshine->SetVisibility(true);
}

void FFieldworkCamera::Experiment(const FString& Pass)
{
    auto& Flags=View->EngineShowFlags;
    if(Pass==TEXT("Light"))Flags.SetLightingOnlyOverride(true);
    else if(Pass==TEXT("Mirror"))Flags.SetReflectionOverride(true);
    else if(Pass==TEXT("NoSpecular"))Flags.SetSpecular(false);
    else if(Pass==TEXT("NoSky"))Flags.SetSkyLighting(false);
    else if(Pass==TEXT("NoDirect"))Flags.SetDirectLighting(false);
    else if(Pass==TEXT("NoBounce"))Star->Planetshine->SetVisibility(false);
    else if(Pass==TEXT("NoBloom"))Flags.SetBloom(false);
    else if(Pass==TEXT("NoSharpen"))
    {
        if(auto* C=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Tonemapper.Sharpen")))C->Set(0.f,ECVF_SetByCode);
    }
    else if(Pass==TEXT("NoGrade"))Flags.SetColorGrading(false);
    else if(Pass==TEXT("NoLocal"))Flags.SetLocalExposure(false);
    else if(Pass==TEXT("Unlit"))Flags.SetLighting(false);
    else if(Pass==TEXT("EVminus1"))Lens->PostProcessSettings.AutoExposureBias-=1.f;
    else if(Pass==TEXT("Daylight"))Lens->PostProcessSettings.WhiteTemp=6500.f;
    else if(Pass==TEXT("Filter"))
    {
        if(LampColors.IsEmpty())
        {
            TInlineComponentArray<USpotLightComponent*> Lamps(P->Exchange.Get());
            for(auto* Lamp:Lamps)
            {
                LampColors.Add(Lamp,Lamp->GetLightColor());
                Lamp->SetLightColor(FLinearColor(1.f,.44f,.14f));
            }
        }
    }
    else if(Pass==TEXT("Slot"))
    {
        if(SavedSurfaces.IsEmpty())
        {
            UMaterialInterface* Neutral=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Survey/SettlementArt/Finishes/MI_BrushedNickel.MI_BrushedNickel"));
            TInlineComponentArray<UStaticMeshComponent*> Meshes(P->Exchange.Get());
            for(auto* C:Meshes)if(C->GetNumMaterials()>0 && C->GetMaterial(0) && C->GetMaterial(0)->GetName()==TEXT("M_Alloy") && Neutral)
            {
                SavedSurfaces.Add(C,C->GetMaterials());
                C->SetMaterial(0,Neutral);
            }
        }
    }
    else if(!Pass.IsEmpty() && Pass!=TEXT("Final"))
    {
        const FString Path=FString::Printf(TEXT("/Engine/BufferVisualization/%s.%s"),*Pass,*Pass);
        UMaterialInterface* M=LoadObject<UMaterialInterface>(nullptr,*Path);
        if(M)
        {
            Flags.SetColorGrading(false);
            Flags.SetLocalExposure(false);
            Flags.SetBloom(false);
            Lens->PostProcessSettings.WhiteTemp=6500.f;
            Lens->PostProcessSettings.AutoExposureBias=0.f;
            Lens->AddOrUpdateBlendable(M);
        }
        else if(Frame==0)Test.AddError(TEXT("Missing pass ")+Path);
    }
}

void FFieldworkCamera::Sample(double T)
{
    if(Active().Name==TEXT("08-rider") && Index==0 && FParse::Param(FCommandLine::Get(),TEXT("FitRiders")))
    {
        FString Fit=TEXT("seat_x,seat_y,bone,r00,r01,r02,x,r10,r11,r12,y,r20,r21,r22,z\n");
        TInlineComponentArray<USurveySuit*> People(Port);
        for(const auto* Rider:People)
        {
            auto* Seat=Rider->GetAttachParent();
            if(!Seat || !Seat->GetAttachParent() || Seat->GetAttachParent()->GetFName()!=TEXT("ExpressCar"))continue;
            const FVector Origin=Seat->GetRelativeLocation();
            const FTransform InCar=Rider->GetComponentTransform().GetRelativeTransform(Port->CarFrame());
            const auto& Bind=Rider->GetSkinnedAsset()->GetRefSkeleton();
            const auto& Current=Rider->GetComponentSpaceTransforms();
            TArray<FTransform> Rest;
            for(int32 I=0;I<Bind.GetNum();++I)
            {
                const int32 Parent=Bind.GetParentIndex(I);
                FTransform Chain=Bind.GetRefBonePose()[I];
                if(Parent>=0)Chain*=Rest[Parent];
                Rest.Add(Chain);
                const FTransform Delta=Chain.Inverse()*Current[I]*InCar;
                Fit+=FString::Printf(TEXT("%.3f,%.3f,%s"),Origin.X,Origin.Y,*Bind.GetBoneName(I).ToString());
                const FVector X=Delta.TransformVector(FVector::XAxisVector),Y=Delta.TransformVector(FVector::YAxisVector),
                    Z=Delta.TransformVector(FVector::ZAxisVector),Location=Delta.GetLocation();
                for(int32 K=0;K<3;++K)Fit+=FString::Printf(TEXT(",%.8f,%.8f,%.8f,%.6f"),X[K],Y[K],Z[K],Location[K]);
                Fit+=TEXT("\n");
            }
        }
        FFileHelper::SaveStringToFile(Fit,*(Dir/TEXT("seated.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }
    if(bSiteReport && Active().Route==3)
    {
        SurveyApron();
        bSiteReport=false;
    }
    const FVector Eye=Camera->GetActorLocation(),Centre=Ship->GetActorLocation();
    const FRotator Rotation=Camera->GetActorRotation();
    const FVector Sun=-Star->Sunlight->GetForwardVector();
    const auto AirData=P->WeatherAt(P->BodyFrame,Eye);
    const auto& S=Lens->PostProcessSettings;
    const auto& H=Ship->Hardware;
    Views+=FString::Printf(TEXT("%d,%s,%.6f,%.5f,%.5f,%.5f,%.6f,%.6f,%.6f,%.3f,%.6f,%d,%.6f,%.6f,%.6f,%.6f,%.4f,%.4f,%.4f,%.4f,%.1f,%.3f,%.5f,%.4f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.5f,%.6f,%.6f,%.6f,%.6f,%.6f,%d,%.5f\n"),
        Active().Route,*Active().Name,T,Eye.X,Eye.Y,Eye.Z,Rotation.Pitch,Rotation.Yaw,Rotation.Roll,
        Lens->FieldOfView,Scene->Seconds,int32(P->BodyFrame),Sun.X,Sun.Y,Sun.Z,Star->VisibleSun,
        Star->Sunlight->Intensity,Sky->Intensity,Star->Planetshine->Intensity,S.AutoExposureBias,S.WhiteTemp,S.BloomIntensity,
        AirData.PressurePa,AirData.AirK,AirData.DustDepth,AirData.Wind.X,AirData.Wind.Y,AirData.Wind.Z,
        Centre.X,Centre.Y,Centre.Z,H.Gear,H.Stair,P->Crew.Hatch,H.Exhaust,H.LiftExhaust,P->Suit->GetPredictedLODLevel(),PressureTravel*1000.);
    const int32 SampleCount=bTime?Timings:(Active().Frames|1);
    if(Index==0 || Index==SampleCount/2 || Index==SampleCount-1)
    {
        Energy+=FString::Printf(TEXT("%s,%d,%.6f,%.8f,%.9f,%d,%d,%d\n"),*Active().Name,Index,
            Star->DirectLux,Star->ReflectedLux,Star->Planetshine->Intensity,int(Star->Planetshine->IsVisible()),
            int(Star->Planetshine->CastShadows),int(Star->Sunlight->CastShadows));
        for(auto Weak:InspectionMaps)if(auto* Tex=Weak.Get())
            Trace+=FString::Printf(TEXT("%s,%.5f,%s,%d,%d\n"),*Active().Name,T,*Tex->GetName(),Tex->GetNumResidentMips(),Tex->GetNumMips());
    }
}

void FFieldworkCamera::End()
{
    if(ShotHandle.IsValid())UGameViewportClient::OnScreenshotCaptured().Remove(ShotHandle);
    ResetExperiment();
    Save(TEXT("lights-sampled.csv"),Energy);
    Save(TEXT("poses.csv"),Views);Save(TEXT("mips.csv"),Trace);
    Save(TEXT("bindings.csv"),Bindings);
    for(auto Weak:IsolatedCasters)if(auto* C=Weak.Get())C->SetCastShadow(true);
    for(auto Pair:FixtureRadii)Pair.Key->SetAttenuationRadius(Pair.Value);
    if(Flood){Flood->SetAttenuationRadius(FloodRadius);Flood->SetLightColor(FloodColour);Flood->MarkRenderStateDirty();}
    for(auto Pair:PortControl){Pair.Key->SetLightColor(Pair.Value.Key);Pair.Key->SetIntensity(Pair.Value.Value);}
    for(auto Weak:LightTest)if(auto* Lamp=Weak.Get())Lamp->SetCastShadows(true);
    if(bTime)Save(TEXT("frames.csv"),Data);
    if(bFrameCosts)Save(TEXT("costs.csv"),FrameCosts);
    if(bCheckDeck)Ship->SetPilotControls(.5,0.,0.,0.,.1);
    if(!bTime)Test.TestEqual(TEXT("One still per camera path"),StillCount,Marks.Num());
    ResetFleet();
    for(auto Weak:Exhibits)if(auto* C=Weak.Get())C->DestroyComponent();
    if(Equipment)Equipment->Destroy();
    Switch(ESurveyBody::Meridian);
    Port->RestoreService(true,0.);
    Ship->SetActorTransform(Parked);
    Ship->SetPilotAboard(false);Ship->Hardware.SetPower(0.,0.);Ship->Hardware.Restore(1.,1.,true,false);
    P->Crew.Hatch=0.;Ship->SetHatch(0.);
    P->SetActorTransform(Home);P->SetActorHiddenInGame(false);
    P->SetActorTickEnabled(true);Ship->SetActorTickEnabled(true);Star->SetActorTickEnabled(true);
    if(PC->GetHUD())PC->GetHUD()->bShowHUD=WasHUD;
    PC->SetViewTarget(P);Camera->Destroy();
}

bool FFieldworkCamera::Update()
{
    if(bWaiting)
    {
        if(FPlatformTime::Seconds()-LastTime>12.)
        {
            Test.AddError(TEXT("Viewport capture timed out at ")+Active().Name);
            End();return true;
        }
        return false;
    }
    const double Now=FPlatformTime::Seconds();
    if(Frame>0 && bTime)
    {
        FRHIMemoryStats Memory;
        RHIGetMemoryStats(Memory);
        FTextureMemoryStats Texture;
        RHIGetTextureMemoryStats(Texture);
        const int32 Ordinal=Frame-1-Preroll;
        if(bFrameCosts)
        {
            auto Ms=[](uint32 Cycles){return FPlatformTime::ToMilliseconds(Cycles);};
            FrameCosts+=FString::Printf(TEXT("%s,%d,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%.4f,%llu,%d,%d\n"),
                *Active().Name,Ordinal,(Now-LastTime)*1000.,Ms(GGameThreadTime),Ms(GGameThreadWaitTime),
                Ms(GRenderThreadTime),Ms(GRenderThreadWaitTime),Ms(GRHIThreadTime),Ms(RHIGetGPUFrameCycles()),
                static_cast<unsigned long long>(GFrameCounter),GNumPrimitivesDrawnRHI[0],GNumDrawCallsRHI[0]);
        }
        Data+=FString::Printf(TEXT("%d,%s,%s,%d,%.4f,%.3f,%.3f,%.3f,%.3f,%d,%d,%d\n"),
            Active().Route,*Active().Name,Ordinal<0?TEXT("cut"):TEXT("move"),Ordinal,(Now-LastTime)*1000.,
            Memory.UsedLocal/1048576.,Memory.BudgetLocal/1048576.,Texture.StreamingMemorySize/1048576.,Texture.NonStreamingMemorySize/1048576.,
            IStreamingManager::Get().GetNumWantingResources(),GNumDrawCallsRHI[0],GNumPrimitivesDrawnRHI[0]);
    }
    if(Frame>0 && Frame>=Preroll+(bTime?Timings:bFilm?(Active().Frames|1):1))
    {
        if(bFilm)
        {
            Test.TestEqual(TEXT("Frame count for ")+Active().Name,Record.Count,Active().Frames|1);
            Test.TestTrue(TEXT("Encoder for ")+Active().Name,Record.Finish());
        }
        ResetExperiment();
        ++Shot; Frame=0;
        if(Shot==Marks.Num()){End();return true;}
    }
    LastTime=FPlatformTime::Seconds();
    if(!Frame)
    {
        UE_LOG(LogTemp,Display,TEXT("ArtRec %d/%d %s"),Shot+1,Marks.Num(),*Active().Name);
        if(Equipment){Equipment->SetActorHiddenInGame(true);Equipment->SetActorEnableCollision(false);}
        Preroll=bQuick?8:bPass?25:bTime?48:40;
        PC->PlayerCameraManager->SetGameCameraCutThisFrame();
        P->SetActorHiddenInGame(true);
        P->Suit->ResetContacts();
        if(Active().Route!=11 && Active().Route!=12 && Active().Route!=13)Switch(ESurveyBody::Meridian);
        Ship->SetActorTransform(Parked);Ship->SetPilotAboard(false);
        Ship->SetChaseView(false);
        P->Crew.Hatch=0.;Ship->SetHatch(0.);
        Ship->Hardware.SetPower(0.,0.);Ship->Hardware.Restore(1.,1.,true,false);
        Epoch=ClockFraction*SurveyEphemeris::Body(ESurveyBody::Meridian).PeriodS;PressureTravel=0.;
        ResetFleet();
        StageFleet(Active().Route==7 && !Active().Name.StartsWith(TEXT("07-live-")));
    }
    Scene->Seconds=Epoch;
    Index=FMath::Max(0,Frame-Preroll);
    const int32 Duration=bTime?Timings:bFilm?(Active().Frames|1):1;
    const double T=Duration>1?double(Index)/(Duration-1):.5;
    Ship->Hardware.Advance(1./24.);
    Active().Pose(T);
    const FVector Eye=Camera->GetActorLocation();
    Star->IlluminateAt(Eye);
    // Diagnostic azimuth/elevation only. The normal review and its sky are
    // driven by the ephemeris. The recorded vector always describes the key.
    if((KeyTurn!=0. || KeyHeight>-89.) && P->BodyFrame==ESurveyBody::Meridian && Active().Route<=10)
    {
        const FVector Up=Apron.GetUnitAxis(EAxis::Z);
        FVector Sun=FQuat(Up,FMath::DegreesToRadians(KeyTurn)).RotateVector(-Star->Sunlight->GetForwardVector());
        if(KeyHeight>-89.)
        {
            const double Angle=FMath::DegreesToRadians(KeyHeight);
            Sun=FVector::VectorPlaneProject(Sun,Up).GetSafeNormal()*FMath::Cos(Angle)+Up*FMath::Sin(Angle);
        }
        Star->Sunlight->SetWorldRotation((-Sun).Rotation());
    }
    if(!P->bFlying)P->Camera->SetWorldLocationAndRotation(Eye,Camera->GetActorQuat());
    if(!Frame){P->NextWeatherDisplay=0.;P->TickWeather(0.);}
    P->UpdateDustView();P->UpdateSurveyLamp();
    Lens->PostProcessSettings=P->Camera->PostProcessSettings;
    if(FillScale!=1.f)Sky->SetIntensity(Sky->Intensity*FillScale);
    if(DirectScale!=1.f)Star->Sunlight->SetIntensity(Star->Sunlight->Intensity*DirectScale);
    if(ExposureDelta!=0.f)Lens->PostProcessSettings.AutoExposureBias+=ExposureDelta;
    if(bPass)Experiment(Active().Pass);
    if(FParse::Param(FCommandLine::Get(),TEXT("MassingStudy")))
        View->EngineShowFlags.SetLightingOnlyOverride(true);
    if(!Frame)
    {
        Sky->SetWorldLocation(Eye+SurveySystem::LocalCm(P->BodyFrame,Eye,World).GetSafeNormal()*420.);
        Sky->RecaptureSky();
    }
    if(Frame>=Preroll)
    {
        Sample(T);
        if(!bTime)
        {
            bWaiting=true;
            if(Index==Duration/2)CurrentStill=Active().Name+TEXT(".jpg");
            FScreenshotRequest::RequestScreenshot(false);
        }
    }
    ++Frame;
    return false;
}


void FFieldworkCamera::StageFleet(bool ActiveNow)
{
    const FVector Tern(-18.,-9.,2.11),Wisp(39.,8.,1.15),Bale(-32.,-35.,34.60);
    if(ActiveNow && Exhibits.IsEmpty())
    {
        auto Part=[this](FString Family,FString Piece,FVector At)
        {
            if(auto* Mesh=SurveyArt::Attach(*Port,*(TEXT("Fleet/")+Family),*(Family+TEXT("_")+Piece),At*100.))
                Exhibits.Add(Mesh);
            else Test.AddError(TEXT("Fleet piece missing ")+Family+Piece);
        };
        Part(TEXT("Tern"),TEXT("Hull"),Tern);
        Part(TEXT("Tern"),TEXT("Cockpit"),Tern);
        Part(TEXT("Tern"),TEXT("Canopy"),Tern+FVector(.25,0.,.70));
        Part(TEXT("Tern"),TEXT("GearNose"),Tern+FVector(4.86,0.,-.2));
        for(const double S:{-1.,1.})
        {
            const FString Side=S<0.?TEXT("Port"):TEXT("Starboard");
            Part(TEXT("Tern"),TEXT("Gear")+Side,Tern+FVector(-2.01,S*1.9733,-.24));
            Part(TEXT("Tern"),TEXT("Elevon")+Side,Tern+FVector(-2.38,S*3.15,.14));
            Part(TEXT("Tern"),TEXT("Bay")+Side,Tern+FVector(-.21,S*.77,-.39));
        }
        Part(TEXT("Wisp"),TEXT("Hull"),Wisp);
        Part(TEXT("Bale"),TEXT("Hull"),Bale);
        Bind(Port,true);
    }
    for(auto Weak:Exhibits)if(auto* C=Weak.Get())C->SetVisibility(ActiveNow);
}

void FFieldworkCamera::ReadFleet(APortFlightOperations& Line)
{
    // Read the relative frame of each actual component after Animate. For
    // deployed gear record the distance to the port surface in the tangent
    // frame here, then test the tread vertices against the pad in Blender.
    const double Ground=Apron.InverseTransformPosition(Port->PadPosition(0)).Z;
    FString Log=TEXT("step,part,x_cm,y_cm,z_cm,qx,qy,qz,qw,visible,rig_floor_cm,bounds_foot_cm\n");
    const FTransform Rig=Line.PlayerRig->GetComponentTransform();
    const double RigFloor=Apron.InverseTransformPosition(Rig.GetLocation()).Z-Ground;
    for(int32 Step=0;Step<=200;++Step)
    {
        const double T=Step/200.;
        Line.Gear=1.-T;
        Line.Canopy=T;
        Line.WaveAge=T;
        FPortFlightLog Pose;
        Pose.Bank=42.*FMath::Sin(T*UE_DOUBLE_PI);
        Pose.bGearDown=T<.5;
        Line.Animate(0.,&Pose);
        for(auto& Entry:Line.MovingParts)
        {
            auto* Part=Entry.Value.Mesh;
            if(!Part || !Part->GetStaticMesh())continue;
            const auto X=Part->GetRelativeTransform();
            const auto V=X.GetLocation();
            const auto Q=X.GetRotation();
            const FTransform Local=Part->GetComponentTransform().GetRelativeTransform(Apron);
            const double Foot=Part->GetStaticMesh()->GetBoundingBox().TransformBy(Local).Min.Z-Ground;
            Log+=FString::Printf(TEXT("%d,%s,%.6f,%.6f,%.6f,%.10f,%.10f,%.10f,%.10f,%d,%.6f,%.6f\n"),
                Step,*Entry.Key.ToString(),V.X,V.Y,V.Z,Q.X,Q.Y,Q.Z,Q.W,int32(Part->IsVisible()),RigFloor,Foot);
        }
    }
    Save(TEXT("fleet.csv"),Log);
}
void FFieldworkCamera::ResetFleet()
{
    if(bHaveFleetPose && P->FlightOps)
    {
        auto* Line=P->FlightOps.Get();
        Line->PlayerRig->SetRelativeTransform(FleetPose);
        Line->Gear=FleetGear;
        Line->Canopy=FleetCanopy;
        Line->WaveAge=FleetAge;
        Line->Animate(0.,nullptr);
    }
}

void FFieldworkCamera::FleetViews()
{
    // The three overview marks keep their original positions. For wheel
    // contact and boarding use the rig the player can approach on the stand.
    auto RigView=[this](const TCHAR* Name,FVector Eye,FVector EndEye,FVector Target,double Fov,int32 Move=0)
    {
        Add(7,Name,[=,this](double T)
        {
            auto* Line=P->FlightOps.Get();
            if(!Line || Line->IsHidden() || Line->CurrentRig!=0)
            {
                Test.AddError(TEXT("Meridian live flight line missing"));return;
            }
            if(!bHaveFleetPose)
            {
                bHaveFleetPose=true;
                FleetPose=Line->PlayerRig->GetRelativeTransform();
                FleetGear=Line->Gear;FleetCanopy=Line->Canopy;FleetAge=Line->WaveAge;
                Test.TestEqual(TEXT("Tern articulated pieces"),Line->MovingParts.Num(),10);
                const FVector RigCm=Apron.InverseTransformPosition(Line->PlayerRig->GetComponentLocation());
                UE_LOG(LogTemp,Display,TEXT("Fieldwork flight datum %s cm, stand %.4f cm"),
                    *RigCm.ToString(),Apron.InverseTransformPosition(Port->PadPosition(0)).Z);
                ReadFleet(*Line);
            }
            Line->PlayerRig->SetRelativeTransform(FleetPose);
            FPortFlightLog State;
            const double Phase=.5-.5*FMath::Cos(T*UE_DOUBLE_PI);
            if(Move==2 || Move==3)
                Line->PlayerRig->AddLocalOffset(FVector(0.,0.,740.));
            Line->Canopy=Move==1?Phase:Move?0.:1.;
            Line->Gear=Move==2?1.-Phase:Move==3?0.:1.;
            Line->WaveAge=Move==4?T:10.;
            State.Bank=Move==3?42.*FMath::Sin(T*UE_DOUBLE_PI):0.;
            State.bGearDown=Line->Gear>.5;
            Line->Animate(0.,&State);
            const FTransform Source=Line->PlayerRig->GetComponentTransform();
            Look(Source,FMath::Lerp(Eye,EndEye,T),Target,Fov);
        },Move==2?97:73);
    };
    RigView(TEXT("live-line"),{15.46,-13.67,-.101},{18.4,-3.46,.523},{.13,5.6,.38},76.);
    RigView(TEXT("live-ground"),{6.51,-9.38,-1.335},{2.2,-10.21,-1.296},{.86,.0,-.868},76.);
    RigView(TEXT("live-nose"),{6.455,-1.30,-1.213},{4.22,-1.36,-1.522},{5.143,0,-1.072},69.);
    RigView(TEXT("live-rear"),{-3.87,-3.42,-1.42},{-1.756,-3.78,-1.29},{-2.18,-2.1,-1.158},70.);
    RigView(TEXT("live-glass"),{4.776,-2.470,1.559},{.676,-3.378,1.225},{1.77,0.,.898},69.,1);
    RigView(TEXT("live-hood"),{-1.914,2.919,1.731},{.935,3.149,1.354},{.76,.365,.873},58.,1);
    RigView(TEXT("live-wheel"),{7.638,-4.47,-2.735},{-1.028,-5.253,-2.41},{3.52,0.,-.594},72.,2);
    RigView(TEXT("live-landing"),{-6.68,-5.446,-2.749},{.38,-5.38,-2.321},{-2.16,-.98,-.451},72.,2);
    RigView(TEXT("live-trailing"),{-6.236,-5.217,1.892},{-.867,-6.045,.72},{-2.57,-3.143,.2},59.,3);
    RigView(TEXT("live-fold"),{1.48,-2.17,-1.484},{-2.34,-2.68,-1.337},{-.21,-.884,-.486},64.,4);
    RigView(TEXT("live-livery"),{6.85,-2.18,1.282},{1.32,-4.343,2.752},{3.74,-.707,.461},66.);
    RigView(TEXT("live-deck"),{1.44,-.053,.96},{1.44,.053,.96},{4.6,0.,.516},82.,5);
    RigView(TEXT("live-stern"),{-8.941,.872,.91},{-7.777,4.432,1.561},{-4.868,.41,.503},76.);
    auto Close=[this](const TCHAR* Name,FVector Body,FVector A,FVector B,FVector Focus,double Fov)
    {
        Add(7,Name,[=,this](double T){Look(Apron,Body+FMath::Lerp(A,B,T),Body+Focus,Fov);},73);
    };
    const FVector W(39.,8.,1.15),B(-32.,-35.,34.60);
    Close(TEXT("parcel"),W,{4.52,-6.787,.441},{-3.347,-5.961,.65},{0.,-.48,.018},76.);
    Close(TEXT("parcel-door"),W,{1.338,-3.344,.21},{-1.837,-3.444,.629},{-.146,-1.10,.123},70.);
    Close(TEXT("parcel-keel"),W,{5.3,4.639,-.62},{1.427,6.214,-.818},{0.,.44,-.521},68.);
    Close(TEXT("parcel-dorsal"),W,{-7.117,2.121,4.288},{-5.618,-1.064,5.323},{-.465,0.,.45},70.);
    Close(TEXT("parcel-stern"),W,{-6.251,-2.711,1.092},{-7.446,1.023,.816},{-3.511,0.,-.038},70.);
    Close(TEXT("freight"),B,{-12.852,14.87,7.971},{6.633,18.854,6.703},{-.596,0.,.409},75.);
    Close(TEXT("freight-saddle"),B,{5.14,-6.89,.653},{-4.56,-7.025,.29},{.67,-1.755,.61},77.);
    Close(TEXT("freight-rack"),B,{4.26,-3.776,4.139},{-2.951,-3.212,3.928},{-.53,-.897,1.09},77.);
    Close(TEXT("freight-nose"),B,{12.502,5.927,1.427},{13.47,-4.271,1.698},{6.54,0.,.193},75.);
    Close(TEXT("freight-return"),B,{-13.634,-10.326,-3.89},{-15.453,5.726,-3.826},{-5.28,.344,.054},72.);
}

void FFieldworkCamera::DeckViews()
{
    auto ViewPart=[this](int32 Route,const TCHAR* Name,FVector A,FVector B,FVector Focus,double Fov)
    {
        Add(Route,Name,[=,this](double T){Look(Parked,FMath::Lerp(A,B,T),Focus,Fov);},49);
    };
    ViewPart(4,TEXT("windscreen"),{8.16,-2.34,2.68},{7.67,2.41,2.56},{4.81,0.,1.56},61.);
    ViewPart(4,TEXT("forecap"),{9.38,2.14,.33},{8.18,3.04,.53},{5.94,.38,.21},58.);
    ViewPart(4,TEXT("cheek"),{5.7,-3.17,2.1},{4.28,-3.4,1.47},{4.33,-.12,1.352},61.);
    ViewPart(4,TEXT("portspar"),{1.4,-14.4,-.17},{-3.2,-14.6,.97},{-2.86,-9.61,.63},64.);
    ViewPart(4,TEXT("starspar"),{1.4,14.4,-.17},{-3.2,14.6,.97},{-2.86,9.61,.63},64.);
    ViewPart(4,TEXT("cellport"),{1.74,-7.609,.192},{-1.63,-9.106,-.633},{-.804,-7.283,1.226},60.);
    ViewPart(4,TEXT("cellstar"),{-1.63,9.106,-.633},{1.74,7.609,.192},{-.804,7.283,1.226},60.);
    ViewPart(4,TEXT("service"),{3.732,2.182,3.971},{.133,2.771,3.944},{2.234,.48,1.652},59.);
    ViewPart(4,TEXT("serviceport"),{1.324,-2.698,3.418},{3.44,-3.466,3.611},{2.293,-.48,1.722},66.);
    ViewPart(4,TEXT("beam"),{12.17,-2.43,.21},{12.17,2.43,.17},{-1.,0.,.54},93.);
    ViewPart(4,TEXT("packing"),{.73,-.159,.99},{1.09,.17,.71},{.90,1.21,.808},78.);
    ViewPart(4,TEXT("strike"),{1.45,1.96,1.216},{1.97,1.9,.263},{1.235,1.243,.75},61.);
    Add(4,TEXT("dog"),[this](double T)
    {
        P->Crew.Hatch=T;Ship->SetHatch(T);
        Look(Parked,{2.33,.23,.76},{.80,1.40,.69},74.);
    },73);
    Add(4,TEXT("rise"),[this](double T)
    {
        P->Crew.Hatch=T;Ship->SetHatch(T);
        Look(Parked,{.84,3.08,1.758},{.78,1.48,.748},69.);
    },73);
    for(int32 I=0;I<2;++I)
        Add(5,I?TEXT("nosepad"):TEXT("aftpad"),[this,I](double T)
        {
            const double G=I?T:1.-T;
            if(!Ship->Hardware.PilotAboard())Ship->SetPilotAboard(true);
            Ship->Hardware.Restore(G,0.,G>.5,false);
            Look(Parked,I?FVector(4.34,4.09,-1.52):FVector(-7.28,-3.98,-1.26),
                I?FVector(1.38,1.03,-1.17):FVector(-5.125,-1.056,-1.17),66.);
        },97);
    Add(5,TEXT("keel"),[this](double T)
    {
        const double G=.5+.5*FMath::Cos(2.*PI*T);
        if(!Ship->Hardware.PilotAboard())Ship->SetPilotAboard(true);
        Ship->Hardware.Restore(G,0.,G>.5,false);
        Look(Parked,{4.92,-.17,-1.95},{-.94,.06,-.819},72.);
    },145);
    Add(5,TEXT("fold"),[this](double T)
    {
        Ship->Hardware.Restore(1.,1.-T,true,false);
        Look(Parked,{3.165,4.22,-.823},{.842,2.18,-.791},79.);
    },97);
    Add(5,TEXT("handrail"),[this](double T)
    {
        Ship->Hardware.Restore(1.,T,true,false);
        Look(Parked,{-.98,3.882,1.502},{.817,2.521,-.726},78.);
    },97);
    Add(5,TEXT("railside"),[this](double T)
    {
        Ship->Hardware.Restore(1.,T,true,false);
        Look(Parked,{-.98,3.882,.978},{.817,2.521,-.726},78.);
    },97);
    ViewPart(5,TEXT("bells"),{-11.74,1.4,.369},{-11.74,-1.56,.645},{-7.93,0.,.348},57.);
    ViewPart(5,TEXT("rack"),{-7.61,3.48,1.746},{-8.0,2.78,2.31},{-6.17,.886,.92},54.);
    ViewPart(6,TEXT("aisle"),{.754,.66,1.32},{2.63,.32,1.31},{4.741,0.,.848},90.);
    ViewPart(6,TEXT("bagrow"),{.711,.94,.824},{.74,.249,1.32},{.667,-.932,.717},86.);
    ViewPart(6,TEXT("clasp"),{.09,.25,.89},{.12,-.12,1.289},{-.1,-.82,1.085},61.);
    ViewPart(6,TEXT("backs"),{2.33,.691,.977},{3.13,.46,1.226},{3.813,.01,.94},68.);
    ViewPart(6,TEXT("cushion"),{4.338,.87,1.254},{4.605,.81,1.061},{4.02,0.,.87},71.);
    ViewPart(6,TEXT("lower"),{.256,.784,.49},{.853,.53,.661},{1.828,-.113,-.243},81.);
    ViewPart(6,TEXT("lockers"),{.531,.598,.13},{.241,-.042,.36},{.884,-.902,.188},69.);
    ViewPart(6,TEXT("headliner"),{1.112,.556,.45},{.723,-.204,.33},{.267,.05,1.654},82.);
    ViewPart(6,TEXT("dials"),{4.038,.248,1.203},{4.054,-.279,1.211},{4.836,.043,1.048},68.);
    ViewPart(6,TEXT("footway"),{4.027,.756,1.096},{4.127,.708,.745},{4.79,.27,.443},71.);
    auto Control=[this](const TCHAR* Name,FVector Eye,FVector Target,double Fov,bool Occupied=true)
    {
        Add(6,Name,[=,this](double T)
        {
            const double Push=-FMath::Cos(2.*PI*T);
            const double Roll=FMath::Sin(2.*PI*T);
            Ship->Hardware.LiftExhaust=.5-.5*Push;
            Ship->SetPilotControls(.5+.5*Push,Push,Roll,Push,.1);
            Ship->Hardware.LiftExhaust=0.;
            Look(Parked,Eye,Target,Fov);
            if(!Occupied)return;
            P->SetActorHiddenInGame(false);
            FCrewPose Pose;
            Pose.Seat=Pose.Reach=Pose.FootWeight=1.;
            Pose.Dt=1./24.;Pose.MovingFrame=true;
            Pose.Feet=Parked.TransformPosition(FVector(398.,0.,-1.));
            Pose.Facing=Parked.GetRotation();
            for(int32 I=0;I<2;++I)
            {
                Pose.HandTargets[I]=Ship->PilotContact(I);
                Pose.GripFrames[I]=Ship->PilotGripFrame(I);
                Pose.FeetTargets[I]=Ship->PilotContact(I+2);
                Pose.PedalNormals[I]=Ship->PilotPedalNormal(I);
            }
            P->Suit->Pose(Pose);
        },97);
    };
    Control(TEXT("sideconsole"),{4.126,-.194,1.247},{4.494,-.507,.941},74.,false);
    Control(TEXT("flyer"),{3.741,.819,1.336},{4.365,.02,.958},83.);
    Control(TEXT("knuckles"),{4.308,.456,1.237},{4.452,-.061,1.057},71.);
    Control(TEXT("quadrant"),{4.408,-.074,1.249},{4.509,-.475,.97},71.);
    Control(TEXT("boots"),{4.569,.505,.738},{4.873,.032,.484},95.);
    Control(TEXT("toes"),{4.628,-.041,.718},{4.916,-.254,.528},80.);
    Control(TEXT("visor"),{5.464,2.258,1.61},{4.045,0.,1.234},52.);
}

void FFieldworkCamera::Plan()
{
    auto Wing=[this](double T){Air({11850.+180.*T,-1250.,1475.},90.,0.,0.,-12.+24.*T,-12.,true);};
    auto City=[this](double T){Look(Apron,{9700.+2400.*T,-4400.+800.*T,3340.-520.*T},{15100.,0.,40.},78.);};
    auto Stand=[this](double T){Look(Parked,{13.8-2.8*T,-10.-2.*T,-.45},{0.,0.,-.13},79.);};
    auto Seat=[this](double T){Air({13550.+210.*T,-1600.,945.},105.,0.,0.,-21.+42.*T,-15.,false);};
    auto Desk=[this](double T){Look(P->Exchange->GetActorTransform(),{2.19-1.34*T,-3.84,1.67},{.35,2.18,1.38},64.);};
    auto East=[this](double T)
    {
        for(auto D:P->FieldDistricts)if(D->Planet()==ESurveyBody::Ferrum)
        {
            Switch(ESurveyBody::Ferrum);
            Look(D->GetActorTransform(),{174.87-1.24*T,21.,1.66},{173.,26.,1.13},62.,true);
        }
    };
    if(bPass)
    {
        for(const TCHAR* Pass:{TEXT("Final"),TEXT("BaseColor"),TEXT("WorldNormal"),TEXT("Roughness"),TEXT("Metallic"),TEXT("Light"),TEXT("Mirror"),TEXT("NoSpecular"),TEXT("NoSky"),TEXT("NoDirect"),TEXT("NoBounce"),TEXT("EVminus1"),TEXT("NoBloom")})
        {
            Add(1,TEXT("wing"),Wing,1,Pass);
            Add(2,TEXT("city"),City,1,Pass);
            Add(3,TEXT("stand"),Stand,1,Pass);
            Add(6,TEXT("seat"),Seat,1,Pass);
            Add(9,TEXT("desk"),Desk,1,Pass);
        }
        for(const TCHAR* Pass:{TEXT("NoGrade"),TEXT("NoLocal"),TEXT("Unlit"),TEXT("NoSharpen")})
        {
            Add(1,TEXT("wing"),Wing,1,Pass);
            Add(9,TEXT("desk"),Desk,1,Pass);
        }
        for(const TCHAR* Pass:{TEXT("Filter"),TEXT("Slot"),TEXT("Daylight")})Add(9,TEXT("desk"),Desk,1,Pass);
        for(const TCHAR* Pass:{TEXT("Final"),TEXT("BaseColor"),TEXT("WorldNormal"),TEXT("SceneDepth"),TEXT("NoDirect")})
            Add(11,TEXT("east"),East,1,Pass);
        Marks.StableSort([](const auto& A,const auto& B){return A.Route<B.Route;});
        return;
    }
    Add(1,TEXT("wing"),Wing,65);
    Add(1,TEXT("below"),[this](double T){Air({13350.+180.*T,-1800.,816.},90.,0.,0.,21.-42.*T,35.,true);},49);
    for(int I=0;I<3;++I)
        Add(1,I==0?TEXT("open"):I==1?TEXT("bay"):TEXT("orbit"),[this,I](double T){
            const FVector At=I==0?FVector(7.75,0.,2.53):I==1?FVector(-37.,-42.,2.53):FVector(0.,0.,350000.);
            Ship->SetActorLocation(Apron.TransformPosition(At*100.));
            Ship->Hardware.Restore(0.,0.,false,I==2);
            Look(Ship->GetActorTransform(),{2.-3.*T,-9.,4.1},{-1.2,-4.7,1.6},62.);
        });
    Add(1,TEXT("bank"),[this](double T){Air({12500.+180.*T,-950.,1360.},90.,0.,22.*FMath::Sin(2.*PI*T),0.,0.,true);},73);
    Add(1,TEXT("reciprocal"),[this](double T){Air({15100.-200.*T,-200.,1240.},100.,180.,0.,14.-28.*T,-17.,true);},49);
    Add(2,TEXT("core"),City,73);
    Add(2,TEXT("plan"),[this](double T){Look(Apron,{13900.,-2550.+500.*T,8680.},{14500.,0.,50.},85.);});
    Add(2,TEXT("west"),[this](double T){Look(Apron,{15700.-2900.*T,1400.,1240.-440.*T},{9150.,-550.,70.},80.);},73);
    Add(2,TEXT("roof"),[this](double T){Look(Apron,{13600.+1100.*T,-820.,595.},{15100.,450.,105.},76.);});
    if(FParse::Param(FCommandLine::Get(),TEXT("DistrictInspection")))
    {
        Add(2,TEXT("inbound"),[this](double T){Look(Apron,{9550.+3530.*T,1400.,780.},{15700.,1300.,120.},80.);},97);
        Add(2,TEXT("southeast"),[this](double T){Look(Apron,{19500.-2400.*T,4400.-800.*T,3340.-520.*T},{15000.,0.,40.},78.);},73);
        Add(2,TEXT("platform"),[this](double T){Look(Apron,{14460.+330.*T,44.,1.71},{15000.,78.,47.},76.,true);});
        Add(2,TEXT("back"),[this](double T){Look(Apron,{14610.-330.*T,44.,1.71},{13500.,34.,24.},76.,true);});
        Add(2,TEXT("edge"),[this](double T){Look(Apron,{9600.+1200.*T,525.,184.},{11100.,1080.,12.},74.,true);},73);
        Add(2,TEXT("wayleave"),[this](double T){Look(Apron,{1900.+1850.*T,165.,136.},{5500.,-620.,45.},76.,true);});
        Add(2,TEXT("fan"),[this](double T){Look(Apron,{12300.-1100.*T,-3900.,580.},{4680.,0.,125.},78.,true);});
        Add(2,TEXT("strata"),[this](double T){Look(Apron,{4015.+44.*T,-442.,1.67},{4041.,-435.,.42},69.,true);},73);
        Add(2,TEXT("windrow"),[this](double T){Look(Apron,{20731.+9.*T,899.-4.*T,1.8},{20744.35,901.46,.37},68.,true);});
        Add(2,TEXT("loose"),[this](double T){Look(Apron,{4386.+7.*T,-108.4,1.39},{4389.78,-105.7,.05},75.,true);});
        Add(2,TEXT("returning"),[this](double T){Look(Apron,{9524.+39.*T,3.,20.},{9543.,42.,.22},76.,true);});
        Add(2,TEXT("cut"),[this](double T){Look(Apron,{19000.+1360.*T,2440.,271.},{21100.,1300.,10.},75.,true);});
        Add(2,TEXT("lift"),[this](double T){Look(Apron,{20162.+125.*T,158.,62.},{20521.,573.,15.},68.,true);});
        Add(2,TEXT("dock"),[this](double T){Look(Apron,{10711.-91.*T,375.,3.1},{10668.,266.,6.},70.,true);});
        Add(2,TEXT("shops"),[this](double T){Look(Apron,{14827.+36.*T,91.,1.72},{14831.+32.*T,111.,3.6},75.,true);},97);
        Add(2,TEXT("machine"),[this](double T){Look(Apron,{14851.-8.*T,101.,1.62},{14848.,107.1,1.95},70.,true);});
        Add(2,TEXT("loading"),[this](double T){Look(Apron,{14872.-40.*T,127.,1.71},{14855.-23.*T,111.,4.2},73.,true);},73);
        Add(2,TEXT("canopy"),[this](double T){Look(Apron,{14558.+30.*T,40.,1.65},{14612.,38.,3.42},73.,true);},73);
        Add(2,TEXT("cabinet"),[this](double T){Look(Apron,{14589.+6.*T,33.,1.54},{14591.75,37.2,1.25},68.,true);});
        Add(2,TEXT("arcade"),[this](double T){Look(Apron,{14985.-70.*T,92.,1.72},{14870.,126.,7.},70.,true);});
    }
    Add(3,TEXT("eye"),Stand);
    Add(3,TEXT("stand"),[this](double T){Look(Apron,{89.,-86.+61.*T,99.},{-6.,0.,.3},83.);});
    Add(3,TEXT("cart"),[this](double T){Look(Apron,{-15.+7.*T,15.,2.04},{-8.,22.,1.75},75.);});
    Add(3,TEXT("handoff"),[this](double T){Look(Apron,{18.4-2.*T,-12.,1.79},{14.,-9.,1.01},68.);});
    Add(3,TEXT("return"),[this](double T){Look(Apron,{-47.,-22.+18.*T,2.03},{7.75,1.,2.6},65.);});
    Add(3,TEXT("round"),[this](double T){
        const double A=2.*PI*T-.76;
        // Keep the original circular survey for paired runs. The supplementary
        // aisle pass follows the path between the courier and trolley.
        const double Aisle=FParse::Param(FCommandLine::Get(),TEXT("PedestrianInspection"))?
            FMath::SmoothStep(.40,.96,-FMath::Sin(A)):0.;
        Look(Parked,{17.6*FMath::Cos(A),(17.6-6.6*Aisle)*FMath::Sin(A),-.45},{.4,0.,.05},85.+14.*Aisle);
    },145);
    Add(3,TEXT("service"),[this](double T){Look(Apron,{-25.-13.*T,-15.-7.*T,2.06},{-65.,-42.,5.2},75.);});
    if(FParse::Param(FCommandLine::Get(),TEXT("StandInspection")))
    {
        auto Inspection=[&](const TCHAR* Key,FVector A,FVector B,FVector Aim,double Fov=69.)
        {
            Add(3,Key,[=,this](double T){Look(Apron,FMath::Lerp(A,B,T),Aim,Fov);},49);
        };
        Inspection(TEXT("plot"),{-1.,-4.,143.},{-1.,4.,143.},{-1.,0.,0.},104.);
        Inspection(TEXT("wheel"),{13.14,-11.,.59},{14.39,-10.49,.65},{13.31,-9.33,.49},54.);
        Inspection(TEXT("jack"),{-13.2,20.4,.59},{-10.3,20.,.8},{-10.5,21.,.56},68.);
        Inspection(TEXT("tread"),{12.8,-9.8,2.01},{18.,-11.,2.2},{20.1,-5.92,.53},75.);
        Inspection(TEXT("lens"),{21.55,-4.91,.58},{20.52,-6.14,.49},{20.,-4.2,.61},72.);
        Inspection(TEXT("hinge"),{6.68,6.3,.64},{10.46,5.5,.63},{8.625,4.13,.6});
        Inspection(TEXT("sole"),{1.85,4.07,.82},{3.4,2.84,.6},{1.62,1.63,.44},64.);
        Inspection(TEXT("shoe"),{8.81,-4.33,.52},{12.31,-3.47,.55},{10.28,-1.51,.62});
        Inspection(TEXT("loader"),{-17.,16.,2.07},{-5.,14.,1.96},{-7.93,21.91,1.94},72.);
        Inspection(TEXT("dockwalk"),{27.,-9.,2.01},{27.,-30.,2.16},{30.4,-60.,3.65});
        Inspection(TEXT("threshold"),{20.,-62.,2.},{24.,-60.,1.96},{31.,-62.,2.15});
        Inspection(TEXT("sump"),{-39.,-11.,1.79},{-33.,-11.,1.8},{-42.,-5.,.23});
        Inspection(TEXT("lip"),{-25.4,3.11,1.08},{-27.,-6.,1.14},{-29.,-8.,.25});
        Inspection(TEXT("apronwest"),{-80.,-52.,12.},{-46.,-26.,8.},{-13.,12.,2.});
        Inspection(TEXT("routes"),{-78.,-91.,116.},{-147.,-194.,147.},{-128.,-234.,1.},79.);
        Inspection(TEXT("shop"),{-156.,-286.,5.},{-128.,-297.,4.},{-118.,-349.,8.7},83.);
        Inspection(TEXT("rails"),{-163.,-311.,3.96},{-159.,-316.,3.96},{-166.,-319.,5.45},77.);
        Inspection(TEXT("bench"),{-92.,-329.,3.92},{-84.,-329.,3.93},{-85.,-336.,2.97});
        Inspection(TEXT("frombay"),{-126.,-344.,5.5},{-81.,-337.,6.},{-111.,-237.,9.8},78.);
        Inspection(TEXT("tower"),{-20.,34.,29.},{-87.,44.,56.},{-65.,78.,67.},62.);
        Inspection(TEXT("stairsback"),{14.,10.,1.93},{6.,8.,2.04},{8.61,2.61,1.7});
        Inspection(TEXT("fromrail"),{65.,11.,2.},{41.,6.,2.},{14.,0.,1.87});
        Inspection(TEXT("sort"),{-19.4,18.8,2.2},{-13.47,18.24,2.11},{-15.58,21.56,1.55},79.);
        Inspection(TEXT("clamp"),{-18.4,20.79,1.91},{-16.93,20.37,1.89},{-15.87,21.337,1.23},73.);
        Inspection(TEXT("roll"),{-13.6,20.4,3.38},{-10.32,20.12,3.27},{-11.842,21.98,2.51},79.);
        Inspection(TEXT("porter"),{-14.,12.8,2.02},{-24.,12.9,1.94},{-19.,16.37,1.26},76.);
        Inspection(TEXT("connect"),{-25.,-9.,1.97},{-26.,-4.4,1.94},{-29.37,-7.37,1.44},73.);
        Inspection(TEXT("interceptor"),{-39.22,-7.,.94},{-41.318,-4.,1.29},{-41.366,-6.,.21},74.);
        Inspection(TEXT("apronbend"),{14.,-213.,5.39},{6.,-262.,3.8},{6.,-313.,1.24},68.);
        Inspection(TEXT("truck"),{8.1,-303.,2.53},{-6.,-309.,2.48},{-85.,-311.,1.947},82.);
        Inspection(TEXT("wharf"),{-71.,-307.,2.29},{-92.,-307.,2.26},{-85.,-313.99,2.3},73.);
        Inspection(TEXT("lowerroad"),{-105.,-310.,2.51},{-91.,-309.,2.61},{4.,-309.,2.2},69.);
        Inspection(TEXT("serviceplan"),{11.,-202.,282.},{11.,-208.,282.},{9.,-205.,0.},82.);
        Inspection(TEXT("vestibule"),{27.1,-57.,1.87},{27.43,-63.,1.86},{30.41,-62.,1.67},84.);
    }
    Add(4,TEXT("latch"),[this](double T){
        P->Crew.Hatch=1.-FMath::Abs(2.*T-1.);Ship->SetHatch(P->Crew.Hatch);
        Look(Parked,{3.54,4.08,-.27},{.91,1.45,.24},66.);
    },81);
    Add(4,TEXT("stairs"),[this](double T){
        Ship->SetHatch(1.);P->Crew.Hatch=1.;
        Look(Parked,{.89,5.55-5.05*T,-.45+2.01*FMath::SmoothStep(.18,.83,T)},{.84,-1.4,1.14},86.);
    },73);
    Add(4,TEXT("landings"),[this](double T){Look(Parked,{3.2,6.-3.*T,-1.53},{.84,3.65,-1.62},64.);});
    for(int I=0;I<2;++I)Add(5,I?TEXT("descent"):TEXT("departure"),[this,I](double T)
    {
        const double U=I?1.-T:T,H=9.*U*U;
        Ship->SetActorLocation(Parked.TransformPosition({0.,0.,100.*H}));
        if(!Ship->Hardware.PilotAboard())Ship->SetPilotAboard(true);
        Ship->Hardware.Restore(1.-FMath::SmoothStep(.42,.93,U),1.-FMath::SmoothStep(0.,.42,U),U<.6,false);
        Ship->Hardware.SetPower(.05+.85*U,.8*FMath::SmoothStep(0.,.3,U),101000.);
        Look(Parked,{I?14.:-14.,I?-7.5:6.3,-.54+H*.64},{-.6,0.,H-.81},76.);
    },81);
    Add(5,TEXT("engine"),[this](double T){Look(Parked,{-11.,-4.+3.*T,1.8},{-6.65,0.,.69},55.);});
    Add(6,TEXT("seat"),Seat,61);
    Add(6,TEXT("sunward"),[this](double T){Air({14550.-210.*T,-1400.,980.},105.,180.,0.,21.-42.*T,-10.,false);},61);
    Add(6,TEXT("cargo"),[this](double T){Look(Parked,{1.31-T,.92,1.0},{.66,-.99,.82},76.);});
    Add(6,TEXT("column"),[this](double T){
        Ship->SetPilotControls(T,.45*FMath::Sin(2.*PI*T),T-.5,T-.5,1./24.);
        Look(Parked,{4.09,-.37+.21*T,1.21},{4.46,0.,.98},57.);
    });
    Add(6,TEXT("pedals"),[this](double T){Look(Parked,{3.97,-.17+.3*T,1.09},{4.66,0.,.38},83.);});
    if(bCheckDeck)DeckViews();
    const FVector Fleet[]={{-18.,-9.,2.11},{39.,8.,1.15},{-32.,-35.,34.60}};
    const TCHAR* Labels[]={TEXT("tern"),TEXT("wisp"),TEXT("bale")};
    for(int I=0;I<3;++I)Add(7,Labels[I],[this,Centre=Fleet[I]](double T)
    {
        Look(Apron,Centre+FVector(14.+3.*T,-18.+3.*T,7.8),Centre,65.);
    });
    if(FParse::Param(FCommandLine::Get(),TEXT("FleetInspection")))FleetViews();
    auto Train=[this](double Fraction,bool CityBound){
        Port->RestoreService(CityBound,Fraction);
        Look(Port->CarFrame(),{2.60,0.,3.04},{3.79,4.,2.66},83.);
    };
    Add(8,TEXT("platform"),[this](double T){auto R=ASurveyPort::RailPoint(0);Look(Apron,R+FVector(-6.+6.*T,5.2,1.75),R+FVector(4.,0.,2.84),76.);});
    Add(8,TEXT("threshold"),[this](double T){
        Port->RestoreService(true,1.);
        const auto Site=Port->CarFrame();
        Look(Site,{3.-4.*T,3.39,3.42},{0.,1.31,2.21},84.);
    });
    Add(8,TEXT("depart"),[Train](double T){Train(.002+.012*T,true);});
    Add(8,TEXT("viaduct"),[Train](double T){Train(.63+.018*T,true);});
    Add(8,TEXT("arrival"),[Train](double T){Train(.983+.016*T,true);});
    Add(8,TEXT("inbound"),[Train](double T){Train(.138+.022*T,false);});
    Add(8,TEXT("car"),[this](double T){Port->RestoreService(true,.853+.008*T);Look(Port->CarFrame(),{3.74-1.5*T,-.34,3.1},{-4.1,.32,2.58},81.);});
    if(FParse::Param(FCommandLine::Get(),TEXT("ExpressInspection")))
    {
        auto Detail=[this](const TCHAR* Name,double Start,double End,bool City,FVector From,FVector To,FVector Target,double Fov)
        {
            Add(8,Name,[this,Start,End,City,From,To,Target,Fov](double T)
            {
                Port->RestoreService(City,FMath::Lerp(Start,End,T));
                Look(Port->CarFrame(),FMath::Lerp(From,To,T),Target,Fov);
            });
        };
        Detail(TEXT("open"),.994,1.,true,{.0,.22,2.81},{.0,.22,2.81},{0.,3.44,2.36},90.);
        Detail(TEXT("shut"),0.,.006,true,{-1.02,4.29,3.04},{.57,4.86,2.79},{0.,1.82,2.67},68.);
        Detail(TEXT("sill"),.003,.0,true,{1.74,2.61,1.97},{1.39,2.69,2.34},{0.,1.71,1.45},66.);
        Detail(TEXT("treads"),1.,1.,false,{0.,6.71,1.43},{.23,4.91,2.08},{0.,2.13,2.11},72.);
        Detail(TEXT("saloon"),.12,.126,true,{-6.72,.15,2.86},{-5.49,-.25,2.88},{1.07,.2,2.39},82.);
        Detail(TEXT("boots"),.235,.241,false,{5.95,-.06,1.91},{4.97,.24,1.87},{4.79,-1.07,1.72},65.);
        Detail(TEXT("rider"),.49,.496,true,{5.88,-.05,2.64},{5.34,.24,2.75},{4.73,-1.01,2.22},65.);
        Detail(TEXT("return"),.62,.626,false,{-3.23,.12,2.91},{-3.76,-.12,2.77},{-4.46,1.05,2.37},65.);
        Detail(TEXT("dispatch"),.161,.166,true,{2.3,-.38,2.949},{2.386,-.37,2.96},{5.88,-9.8,2.35},90.);
        Detail(TEXT("cleaners"),.795,.803,false,{2.3,-.38,3.042},{2.386,-.39,3.047},{3.59,-9.646,2.49},90.);
        Detail(TEXT("drainage"),.528,.539,false,{2.3,-.38,3.042},{2.386,-.39,3.047},{5.98,-9.68,2.402},90.);
        Detail(TEXT("scarps"),.245,.254,true,{2.3,-.37,3.042},{2.37,-.388,3.034},{5.99,-9.618,2.029},90.);
        Detail(TEXT("returnworks"),.46,.474,false,{2.3,-.38,3.047},{2.38,-.37,3.042},{6.41,-9.618,2.33},90.);
        Detail(TEXT("nearside"),.526,.539,true,{2.3,-.38,3.047},{2.38,-.37,3.042},{6.41,-9.618,2.33},90.);
        Detail(TEXT("canyon"),.453,.464,false,{3.1,.87,2.7},{3.089,.824,2.87},{5.45,7.26,2.07},80.);
        Detail(TEXT("wedge"),.21,.218,true,{6.21,.53,3.01},{7.75,-.56,2.86},{8.97,.17,2.81},79.);
        Detail(TEXT("nose"),.262,.268,false,{13.66,-5.4,3.29},{14.59,2.93,3.04},{8.63,.0,2.74},64.);
        Detail(TEXT("truck"),.646,.652,false,{11.33,-5.62,1.07},{5.21,-4.59,.82},{6.86,-.72,.55},76.);
        Detail(TEXT("bearing"),.651,.657,true,{-9.2,5.2,1.52},{-4.71,5.2,.79},{-6.89,.87,.53},77.);
        Detail(TEXT("slope"),.608,.617,true,{-8.65,-4.85,.65},{-4.13,-4.75,.61},{-6.42,-1.314,.42},72.);
        Detail(TEXT("bogie"),.384,.391,false,{-5.6,4.2,1.2},{-7.69,4.18,1.03},{-6.2,1.296,.48},65.);
        Detail(TEXT("gauge"),.609,.614,true,{-9.4,-2.5,.17},{-8.11,-1.9,.33},{-6.22,-.73,.285},84.);
        Detail(TEXT("cant"),.346,.355,false,{10.4,-4.94,1.26},{8.95,-5.78,.86},{6.54,-1.28,.35},71.);
        Detail(TEXT("outer"),.358,.366,true,{-4.12,4.78,1.13},{-7.22,4.39,.68},{-5.98,1.21,.44},73.);
        Detail(TEXT("profile"),.37,.376,true,{1.,-24.,2.63},{9.,-21.,4.4},{0.,0.,2.03},70.);
        Detail(TEXT("bend"),.395,.409,false,{3.99,-45.,13.},{11.,-38.,16.},{-.1,0.,2.1},63.);
    }
    Add(9,TEXT("entry"),[this](double T){Look(P->Exchange->GetActorTransform(),{.1,-9.4+5.4*T,1.7},{.34,2.37,1.39},79.);},73);
    Add(9,TEXT("desk"),Desk);
    Add(9,TEXT("side"),[this](double T){Look(P->Exchange->GetActorTransform(),{-3.7+1.2*T,-.4,1.6},{.54,1.81,1.21},69.);});
    Add(9,TEXT("dial"),[this](double T){Look(P->Exchange->GetActorTransform(),{1.96-.74*T,.23,1.65},{1.39,1.69,1.37},53.);});
    if(FParse::Param(FCommandLine::Get(),TEXT("AssayInspection")))
    {
        const auto Room=P->Exchange->GetActorTransform();
        auto Slice=[this,Room](const TCHAR* Name,FVector A,FVector B,FVector At,double Angle)
        {
            Add(9,Name,[this,Room,A,B,At,Angle](double T){Look(Room,FMath::Lerp(A,B,T),At,Angle);});
        };
        Slice(TEXT("guard"),{.37,3.94,1.66},{1.92,3.92,1.73},{.04,.16,1.38},87.);
        Slice(TEXT("handover"),{-.89,.64,1.56},{.42,.64,1.61},{-.123,2.13,1.387},53.);
        Slice(TEXT("contact"),{-.362,1.334,1.255},{.165,1.39,1.198},{-.113,2.083,1.14},55.);
        Slice(TEXT("pan"),{-1.027,.912,1.56},{-1.636,1.29,1.421},{-.822,1.913,1.192},58.);
        Slice(TEXT("wheel"),{1.91,1.12,1.62},{1.116,1.07,1.48},{1.39,1.69,1.37},47.);
        Slice(TEXT("lock"),{-1.809,1.26,1.67},{-2.736,1.451,1.56},{-2.491,2.94,1.28},68.);
        Slice(TEXT("cores"),{-4.27,1.41,1.69},{-6.02,.73,1.65},{-5.78,3.11,1.457},76.);
        Slice(TEXT("vise"),{-4.078,1.966,1.495},{-5.14,1.827,1.64},{-4.47,2.88,1.137},63.);
        Slice(TEXT("wet"),{3.027,1.123,1.716},{6.44,1.337,1.663},{5.46,3.331,1.445},78.);
        Slice(TEXT("throw"),{1.35,-.53,1.677},{2.138,.76,1.625},{.031,1.861,1.447},71.);
        Slice(TEXT("street"),{2.06,-7.52,1.744},{1.27,-6.31,1.81},{.284,1.053,2.708},86.);
    }
    TActorIterator<AQuarryBasaltOutcrop> Rocks(World);
    if(Test.TestTrue(TEXT("Quarry installed"),bool(Rocks)))
    {
        FTransform Site=Rocks->GetActorTransform();
        Add(10,TEXT("columns"),[this,Site](double T){Look(Site,{-4.33,-2.1+1.06*T,1.32},{-.29,.03,1.18},61.);});
        Add(10,TEXT("reverse"),[this,Site](double T){Look(Site,{3.6,2.4-T,2.07},{.12,.05,1.1},61.);});
        Add(10,TEXT("bore"),[this,Site](double T){Look(Site,{.09+.114*T,-.311,2.13},{.312,-.094,1.10},53.);});
    }

    auto Field=[this](ESurveyBody Body,FVector From,FVector To,FVector At,double Fov,bool Dust=false)
    {
        return [=,this](double T)
        {
            Switch(Body);
            for(auto D:P->FieldDistricts)if(D->Planet()==Body)
            {
                if(Dust && Frame==0)
                {
                    P->MineDust.Reset();
                    for(int I=0;I<230;++I)P->MineDust.Step(.1,.1*I,0.);
                    D->DisplayDust(P->MineDust);
                }
                Look(D->GetActorTransform(),FMath::Lerp(From,To,T),At,Fov,true);
            }
        };
    };
    constexpr auto Iron=ESurveyBody::Ferrum,Ice=ESurveyBody::Rime,Lava=ESurveyBody::Cinder;
    Add(11,TEXT("west"),Field(Iron,{148.,19.,1.83},{153.,20.,1.83},{152.,26.6,1.33},66.));
    Add(11,TEXT("east"),East,49);
    Add(11,TEXT("haul"),Field(Iron,{127.,-6.,8.8},{133.,1.,5.5},{121.,12.,1.1},81.));
    Add(11,TEXT("shelter"),Field(Iron,{86.,10.,1.72},{92.,1.8,1.72},{109.,2.,1.62},78.,true),73);
    Add(12,TEXT("settlement"),Field(Ice,{-36.,-23.,45.},{18.,-13.,14.},{58.,3.,3.},74.),73);
    Add(12,TEXT("frost"),Field(Ice,{150.2,19.,1.76},{152.,24.12,1.7},{152.,26.6,.77},69.),65);
    Add(12,TEXT("sediment"),Field(Ice,{169.9,20.,1.75},{168.,24.2,1.73},{168.,26.6,.83},64.),65);
    Add(12,TEXT("coldstore"),Field(Ice,{50.,4.8,1.91},{55.,2.5,1.91},{62.67,-2.47,2.32},78.));
    Add(12,TEXT("operator"),Field(Ice,{63.6,-.84,1.69},{65.7,-.45,1.7},{67.39,0.,1.59},59.));
    Add(13,TEXT("overlap"),Field(Lava,{157.,20.,1.74},{162.,21.,1.74},{160.,26.6,.88},66.),65);
    Add(13,TEXT("strength"),Field(Lava,{162.3,22.3,1.86},{160.4,24.,1.81},{161.,26.2,.3},57.));
    Add(13,TEXT("refinery"),Field(Lava,{34.,-29.,17.},{43.,-23.,12.},{74.,7.,3.33},75.));
    auto Yard=[this](ESurveyBody Body)
    {
        Switch(Body);
        for(auto D:P->FieldDistricts)if(D->Planet()==Body)
        {
            auto FrameAt=FTransform(D->GetActorQuat(),D->PadPoint()+D->GetActorTransform().TransformVectorNoScale(FVector(400.,-1850.,0.)));
            if(!Equipment)Equipment=World->SpawnActor<APortFlightOperations>(FrameAt.GetLocation(),FrameAt.Rotator());
            if(Frame==0)
            {
                Equipment->SetActorHiddenInGame(false);
                Equipment->SetApron(FrameAt,Body,0);
                if(!EquipmentRecorded.Contains(Body))
                {
                    Bind(Equipment);
                    EquipmentRecorded.Add(Body);
                }
            }
            return FrameAt;
        }
        Test.AddError(TEXT("Missing field base"));
        return FTransform::Identity;
    };
    Add(12,TEXT("carrier"),[this,Yard](double T){
        auto Site=Yard(ESurveyBody::Rime);
        Look(Site,{43.2-T,11.8,1.58},{40.9,12.95,.73},64.,true);
    });
    Add(13,TEXT("skip"),[this,Yard](double T){
        auto Site=Yard(ESurveyBody::Cinder);
        Look(Site,{48.-3.*T,14.85,1.29},{44.,18.,.78},66.,true);
    });
    for(int I=0;I<3;++I)Add(13,I==0?TEXT("insert"):I==1?TEXT("west"):TEXT("east"),[this,Yard,I](double T)
    {
        auto Site=Yard(ESurveyBody::Cinder);
        FPortFlightLog Duty;
        Duty.Start(EPortContract::ShelfSurvey,ESurveyBody::Cinder,false);
        for(int J=0;J<105 && Duty.Leg<I;++J)Duty.AdvanceField(.1,true,true,0);
        const double Seconds=4.45*FMath::SmoothStep(.07,.85,T);
        for(double S=0.;S<Seconds;S+=.1)Duty.AdvanceField(FMath::Min(.1,Seconds-S),true,true,0);
        Equipment->PoseFieldInstruments(Duty);
        PressureTravel=Duty.Samples.PenetrationM;
        auto Pt=PortFlight::GateM(EPortContract::ShelfSurvey,I,1)+FVector(1.27,-1.1,0.);
        Pt.Z=Equipment->GroundZ(Pt.X,Pt.Y);
        Look(Site,Pt+FVector(.95-.6*T,-1.4+.65*T,.52-.29*T),Pt+FVector(0.,0.,.19-.12*T),60.);
    },73);
    auto Dock=[this](FVector From,FVector To,FVector At,double Fov,bool Dark=false)
    {
        return [=,this](double T){
            Epoch=Dark?3454.77:200.;
            Scene->Seconds=Epoch;
            P->Station.Access=EStationAccess::Interior;
            P->Station.PhaseRad=SurveyOrbit::StepPhase(.18,Epoch);
            P->Station.WalkerM=FMath::Lerp(From,To,T);
            P->Station.RelativeMS=FVector::ZeroVector;
            P->Station.ShipM=FVector::ZeroVector;
            P->ApplyStationPose();
            Look(P->StationActor->GetActorTransform(),P->Station.WalkerM,At,Fov);
        };
    };
    auto Approach=[this](double T)
    {
        P->bFlying=true;
        P->Station.Access=EStationAccess::Approach;
        P->Station.ShipM=FVector(-88.+78.*T,1.2*(1.-T),.48*(1.-T));
        P->Station.PhaseRad=.18;
        P->Station.ViewYaw=P->Station.ViewPitch=0.;
        P->Station.RelativeMS=FVector(1.,0.,0.);
        P->ApplyStationPose();
        P->PilotLog.bChase=false;
        P->FreeLook=FVector2D::ZeroVector;
        P->UpdatePilotView(1./24.);
        Camera->SetActorLocationAndRotation(P->Camera->GetComponentLocation(),P->Camera->GetComponentQuat());
        Lens->SetFieldOfView(P->Camera->FieldOfView);
    };
    Add(14,TEXT("sun"),Dock({-63.,-74.,29.},{-33.,-49.,21.},{3.,-1.,.36},68.),73);
    Add(14,TEXT("umbra"),Dock({-63.,-74.,29.},{-33.,-49.,21.},{3.,-1.,.36},68.,true),73);
    Add(14,TEXT("arrays"),Dock({-17.,-9.,4.},{-12.,-6.,4.8},{-8.09,-19.1,1.73},78.));
    Add(14,TEXT("approach"),Approach,97);
    Add(15,TEXT("lock"),Dock({7.,-.21,-.11},{16.,-.16,-.11},{19.81,1.13,-.41},76.),81);
    Add(15,TEXT("well"),Dock({19.9,1.43,-.16},{20.4,6.5,-.16},{21.89,9.31,-.18},78.),65);
    Add(15,TEXT("archive"),Dock({21.4,8.87,-.32},{20.35,9.92,-.32},{19.9,11.49,-.33},68.));
    Add(15,TEXT("night"),Dock({16.,-.16,-.11},{7.,-.21,-.11},{2.,.25,-.48},76.,true),81);
    Add(16,TEXT("receive"),Dock({21.04,9.95,-.25},{21.24,10.25,-.25},{22.43,10.50,-.54},53.),73);
    for(int I=0;I<3;++I)
        Add(16,I==0?TEXT("turn"):I==1?TEXT("boots"):TEXT("walk"),[this,I](double T)
        {
            const FVector Foot(-4.+(I?3.5*T:0.),3.5,.33);
            const FVector Glass=Foot+(I==1?FVector(.67,-1.5,.47):I==2?FVector(1.8,2.5,1.38):FVector(1.6,-.57,1.48));
            Look(Apron,Glass,Foot+FVector(0.,0.,I==1?.32:I==2?.94:1.46),I==2?72.:55.);
            P->SetActorHiddenInGame(false);
            FCrewPose Pose;
            Pose.Feet=Apron.TransformPosition(Foot*100.);
            Pose.Facing=Apron.GetRotation()*FRotator(0.,I?0.:64.*T-40.,0.).Quaternion();
            Pose.LookYaw=30.*FMath::Sin(2.*PI*T);
            Pose.Dt=1./24.;Pose.MetalDeck=true;
            if(I && Frame>Preroll)Pose.Velocity=Apron.GetUnitAxis(EAxis::X)*350.*24./((bTime?Timings:Active().Frames)-1.);
            Pose.DesiredVelocity=Pose.Velocity;
            Pose.SuitControl=!I;
            Pose.Reach=I?0.:FMath::Square(FMath::Sin(PI*T));
            P->Suit->Pose(Pose);
        },73);
    for(int I=0;I<2;++I)Add(17,I?TEXT("in"):TEXT("out"),[this,I](double T)
    {
        const double H=3.5*FMath::Exp((I?1.-T:T)*FMath::Loge(100000.));
        const double Angle=FMath::Lerp(.06,1.04,FMath::SmoothStep(150.,108000.,H));
        const FVector Here(0.,-65.,H);
        Look(Apron,Here,Here+FVector(FMath::Cos(Angle),0.,-FMath::Sin(Angle)),77.);
    },121);
    Add(18,TEXT("stand"),Stand);
    Add(18,TEXT("express"),[Train](double T){Train(.795+.021*T,true);});
    Add(18,TEXT("dust"),Field(Iron,{88.,8.,1.72},{106.,2.,1.72},{114.,2.,1.62},78.,true));
    Add(18,TEXT("capture"),Approach);
    Marks.StableSort([](const auto& A,const auto& B){return A.Route<B.Route;});
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFieldworkReview,"StarProject.Art.Fieldwork",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFieldworkReview::RunTest(const FString&)
{
    FString Folder;
    if(!FParse::Value(FCommandLine::Get(),TEXT("FieldDir="),Folder))return true;
    auto* View=GEngine->GameViewport.Get();
    auto* PC=View?View->GetWorld()->GetFirstPlayerController():nullptr;
    auto* Pawn=PC?Cast<ASurveyPawn>(PC->GetPawn()):nullptr;
    if(!TestNotNull(TEXT("Player available"),Pawn))return false;
    auto Rig=MakeShared<FFieldworkCamera>(*this,Pawn,FPaths::ConvertRelativePathToFull(Folder));
    if(!Rig->Start())return false;
    FAutomationTestFramework::Get().EnqueueLatentCommand(Rig);
    return true;
}
#endif
