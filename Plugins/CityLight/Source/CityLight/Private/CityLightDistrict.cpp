#include "CityLightDistrict.h"
#include "CLNight.h"
#include "CLViews.h"
#include "CLVisibility.h"
#include "CLWaterMap.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Containers/ArrayView.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Engine/Engine.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/Float16.h"
#include "Math/RotationMatrix.h"
#include "Modules/ModuleManager.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"
#include "RHI.h"
#include "RHITypes.h"
#include "UObject/ConstructorHelpers.h"

IMPLEMENT_MODULE(FDefaultModuleImpl, CityLight)
DEFINE_LOG_CATEGORY_STATIC(LogCityLight, Log, All);

namespace {
constexpr int32 AtlasSide=512;
constexpr int32 FieldWidth=cl::FieldW;
constexpr int32 FieldHeight=cl::FieldH;
constexpr int32 FineSide=cl::FineField::Side;
constexpr int32 WaterSide=256;

void ConfigureTexture(UTexture2D* Texture, TextureFilter Filter, TextureAddress Address=TA_Clamp)
{
    Texture->SRGB=false;
    Texture->NeverStream=true;
    Texture->Filter=Filter;
    Texture->AddressX=Address;
    Texture->AddressY=Address;
    Texture->UpdateResource();
}

UTexture2D* MakeSignAtlas(UTexture2D* Override)
{
    if (Override)
    {
        if (Override->GetSizeX()==AtlasSide && Override->GetSizeY()==AtlasSide &&
            !Override->SRGB && Override->NeverStream && !Override->IsCurrentlyVirtualTextured() &&
            Override->Filter==TF_Bilinear && Override->AddressX==TA_Clamp && Override->AddressY==TA_Clamp)
            return Override;
        UE_LOG(LogCityLight,Warning,TEXT("AtlasOverride must be 512x512, linear, bilinear, clamp XY, Never Stream, non-VT. Using generated signs."));
    }
    // Keep the 1 MiB CPU build buffer off the game thread stack. CreateTransient
    // copies the bytes into the initial mip and the staging buffer is then freed.
    const auto Artwork=MakeUnique<cl::Atlas>();
    Artwork->build();
    static_assert(sizeof(Artwork->pixels)==AtlasSide*AtlasSide*4, "Unexpected sign atlas layout");
    const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Artwork->pixels),sizeof(Artwork->pixels));
    UTexture2D* Texture=UTexture2D::CreateTransient(AtlasSide,AtlasSide,PF_R8G8B8A8,NAME_None,Bytes);
    if (Texture) ConfigureTexture(Texture,TF_Bilinear);
    return Texture;
}

UTexture2D* MakeWaterTexture(UTexture2D* Override,bool bSmoothSlopes)
{
    if (Override)
    {
        if (Override->GetSizeX()==WaterSide && Override->GetSizeY()==WaterSide && Override->GetNumMips()==1 &&
            !Override->SRGB && Override->NeverStream && !Override->IsCurrentlyVirtualTextured() &&
            Override->Filter==TF_Bilinear && Override->AddressX==TA_Wrap && Override->AddressY==TA_Wrap &&
            (Override->GetPixelFormat()==PF_R8G8B8A8 || Override->GetPixelFormat()==PF_B8G8R8A8))
            return Override;
        UE_LOG(LogCityLight,Warning,TEXT("WaterOverride must be 256x256 RGBA8, linear, bilinear, wrap XY, no mipmaps, Never Stream, non-VT. Using generated water."));
    }
    const auto Water=MakeUnique<cl::WaterMap>();
    Water->build();
    if (bSmoothSlopes) Water->prefilterSlopes();
    static_assert(sizeof(Water->pixels)==WaterSide*WaterSide*4, "Unexpected water map layout");
    const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Water->pixels),sizeof(Water->pixels));
    UTexture2D* Texture=UTexture2D::CreateTransient(WaterSide,WaterSide,PF_R8G8B8A8,NAME_None,Bytes);
    if (Texture) ConfigureTexture(Texture,TF_Bilinear,TA_Wrap);
    return Texture;
}

FVector VectorOf(cl::V V) { return FVector(V.x, V.y, V.z); }
FTransform PoseOf(const cl::Block& B)
{
    // /Engine/BasicShapes/Cube is 100 cm on each axis, centred at the pivot.
    FQuat Rotation=FQuat::Identity;
    if (B.oriented())
    {
        // Orthonormal panel basis: local X = right x up, Y = right, Z = up.
        const FVector X=VectorOf(cl::crossV(B.right,B.up));
        Rotation=FRotationMatrix::MakeFromXY(X,VectorOf(B.right)).ToQuat();
    }
    return FTransform(Rotation, VectorOf(B.center)*100.0, VectorOf(B.size));
}
FLinearColor AsColor(FVector P)
{
    return FLinearColor(float(P.X),float(P.Y),float(P.Z),1.f);
}
struct FCLInstance
{
    int32 MeshId = INDEX_NONE;
    int32 Record = 0;
    int32 Kind = -1;
    int32 Batch = -1;
    cl::V Center, Size, Right, Up;
    void Remember(const cl::Block& B)
    {
        Center=B.center; Size=B.size; Right=B.right; Up=B.up;
    }
    bool Moved(const cl::Block& B) const
    {
        const auto Different=[](cl::V V) { return cl::dot(V,V)>1.e-10f; };
        return Different(B.center-Center) || Different(B.size-Size) ||
               (B.oriented() && (Different(B.right-Right) || Different(B.up-Up)));
    }
};
struct FCLUpload
{
    FUpdateTextureRegion2D Region;
    TArray<FFloat16> Data;
    FCLUpload(int32 Width, int32 Rows) : Region(0,0,0,0,Width,Rows)
    {
        Data.SetNumZeroed(Rows*Width*4);
    }
    void Write(int32 Record, const cl::Pixel* Pixels, int32 Texels)
    {
        FFloat16* Dest = Data.GetData() + Record*cl::Stride*4;
        for (int32 I=0; I<Texels; ++I)
        {
            const cl::Pixel& A=Pixels[I];
            *Dest++=FFloat16(A.rgb.x);
            *Dest++=FFloat16(A.rgb.y);
            *Dest++=FFloat16(A.rgb.z);
            *Dest++=FFloat16(A.w);
        }
    }
};

struct FCLFineUpload
{
    FUpdateTextureRegion2D Region;
    TArray<uint8> Data;
    explicit FCLFineUpload(const cl::Visibility& Vis)
        : Region(0,0,0,0,FineSide,Vis.dirtyRows)
    {
        // Snapshot the modified prefix. No async command reads the live mask.
        Data.Append(Vis.pixels,Vis.dirtyRows*FineSide*4);
    }
};

template<class Packet>
void SendPixels(UTexture2D* Texture, const TSharedRef<Packet,ESPMode::ThreadSafe>& Upload)
{
    constexpr uint32 BytesPerTexel=sizeof(Upload->Data[0])*4;
    // Keep both source data and the region descriptor alive through the async
    // render-thread transfer, including if the district is rebuilt in the meantime.
    Texture->UpdateTextureRegions(0,1,&Upload->Region,Upload->Region.Width*BytesPerTexel,BytesPerTexel,
        reinterpret_cast<uint8*>(Upload->Data.GetData()),
        [Upload](uint8*,const FUpdateTextureRegion2D*) { (void)Upload; });
}
}
struct FCityLightRuntime
{
    cl::Scene Scene;
    cl::Upgrade FX;
    cl::Visibility Vis;
    TUniquePtr<cl::Stability> Motion;
    TArray<FCLInstance> Items;
    int32 Receivers = 0;
    int32 K = 0;
    int32 Mask = -1;
    int32 Flags = -1;
    ECityPicker Method = ECityPicker::Pavement;
    FVector LastOrigin = FVector::ZeroVector;
    FVector LastEye = FVector::ZeroVector;
    FLinearColor Climate = FLinearColor::Black;
    float LastCar = 0.f;
    bool bDirty = true;
    bool bFailed = false;
    int32 BoundVersion = 0;
    int32 Layout = 0;
};

ACityLightDistrict::ACityLightDistrict()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostUpdateWork;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("DistrictOrigin")));
    Receivers=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("LitBlocks"));
    Emitters=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("UnlitBlocks"));
    Vehicles=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Vehicles"));
    VehicleEmitters=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("VehicleLights"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    for (UInstancedStaticMeshComponent* Mesh : {Receivers.Get(),Emitters.Get(),Vehicles.Get(),VehicleEmitters.Get()})
    {
        Mesh->SetupAttachment(GetRootComponent());
        Mesh->SetMobility(EComponentMobility::Movable);
        Mesh->SetStaticMesh(Cube.Object);
        Mesh->SetCastShadow(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->SetCanEverAffectNavigation(false);
    }
}

void ACityLightDistrict::Populate(cl::Scene& S)
{
    const int32 Layout=LayoutId();
    if (Layout==7) cl::nightDistrict(S);
    else if (Layout>=3) cl::demoV3(S,Layout);
    else if (Layout==2) cl::screenTest(S);
    else cl::upgradedStreet(S,CarX,GetWorld()->GetTimeSeconds(),Layout==1);
    // An opaque backdrop with the analytic sky shader. Leave the ground open.
    const float Front=Layout==7 ? 240.f : 160.f;
    const float CentreX=(Front-80.f)*.5f, WidthX=Front+82.f;
    S.Box(cl::V(Front,0,40),cl::V(1,340,241),cl::Sky,cl::V(),cl::Base);
    S.Box(cl::V(-80,0,40),cl::V(1,340,241),cl::Sky,cl::V(),cl::Base);
    S.Box(cl::V(CentreX,0,160),cl::V(WidthX,340,1),cl::Sky,cl::V(),cl::Base);
    for(int32 Side : {-1,1})
        S.Box(cl::V(CentreX,159.f*Side,40),cl::V(WidthX,1,241),cl::Sky,cl::V(),cl::Base);
}

void ACityLightDistrict::ResetLayout()
{
    // No async command retains State. Texture resources and the shared atlas are
    // reusable, but old block indices and light identities are layout-specific.
    const int32 NextLayout=LayoutId();
    // Night has its own emitter shader for the tower windows. Crossing this
    // boundary requires rebinding even when K and the receiver version match.
    const bool bReuse=State && !State->bFailed && ((State->Layout==7)==(NextLayout==7));
    const int32 PreviousK=bReuse ? State->K : 0;
    const int32 PreviousVersion=bReuse ? State->BoundVersion : 0;
    if (!bReuse) { GlowMID=nullptr; ReceiverMID=nullptr; WaterTexture=nullptr; }
    State.Reset();
    State=MakeShared<FCityLightRuntime>();
    State->Layout=NextLayout;
    State->K=PreviousK;
    State->BoundVersion=PreviousVersion;
    for (UInstancedStaticMeshComponent* Mesh : {Receivers.Get(),Emitters.Get(),Vehicles.Get(),VehicleEmitters.Get()})
    {
        Mesh->ClearInstances();
        Mesh->SetNumCustomDataFloats(2);
    }
}

void ACityLightDistrict::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode()==NM_DedicatedServer) { SetActorTickEnabled(false); return; }
    ResetLayout();
    Table=UTexture2D::CreateTransient(cl::TextureWidth,64,PF_FloatRGBA);
    FieldTexture=UTexture2D::CreateTransient(FieldWidth,FieldHeight,PF_FloatRGBA);
    FineTexture=UTexture2D::CreateTransient(FineSide,FineSide,PF_R8G8B8A8);
    AtlasTexture=MakeSignAtlas(AtlasOverride.Get());
    if (!Table || !FieldTexture || !FineTexture || !AtlasTexture)
    {
        UE_LOG(LogCityLight,Error,TEXT("Failed to allocate the light table, field, visibility texture or sign atlas."));
        SetActorTickEnabled(false);
        return;
    }
    ConfigureTexture(Table,TF_Nearest);
    ConfigureTexture(FieldTexture,TF_Bilinear);
    ConfigureTexture(FineTexture,TF_Bilinear);
    SetActorTickInterval(1.f/FMath::Clamp(UpdatesPerSecond,1.f,60.f));
    Refresh();
}

bool ACityLightDistrict::BindMaterials(int32 K, int32 Version)
{
    const FString Path=FString::Printf(TEXT("/Game/CityLight/M_CL%d_%d.M_CL%d_%d"),Version,K,Version,K);
    UMaterialInterface* Mat=LoadObject<UMaterialInterface>(nullptr,*Path);
    // The V2 comparison changes how panels illuminate receivers, never their front faces.
    const TCHAR* GlowPath=State->Layout==7 ? TEXT("/Game/CityLight/M_CL5_Glow.M_CL5_Glow")
                                            : TEXT("/Game/CityLight/M_CL3_Glow.M_CL3_Glow");
    UMaterialInterface* Glow=LoadObject<UMaterialInterface>(nullptr,GlowPath);
    if (!Mat || !Glow)
    {
        const TCHAR* Msg=TEXT("CityLight: run Tools/build_materials.py in the Editor, then restart Play.");
        UE_LOG(LogCityLight,Error,TEXT("%s"),Msg);
        if (GEngine) GEngine->AddOnScreenDebugMessage(-1,30.f,FColor::Red,Msg);
        return false;
    }
    if (Version==4 && !WaterTexture)
    {
        WaterTexture=MakeWaterTexture(WaterOverride.Get(),State->Layout==7 && bStabilizeNight);
        if (!WaterTexture)
        {
            UE_LOG(LogCityLight,Error,TEXT("Failed to allocate the V4 water texture."));
            return false;
        }
    }
    ReceiverMID=UMaterialInstanceDynamic::Create(Mat,this);
    if (!GlowMID) GlowMID=UMaterialInstanceDynamic::Create(Glow,this);
    if (!ReceiverMID || !GlowMID) return false;
    ReceiverMID->SetTextureParameterValue(TEXT("CLTable"),Table);
    GlowMID->SetTextureParameterValue(TEXT("CLTable"),Table);
    ReceiverMID->SetTextureParameterValue(TEXT("CLAtlas"),AtlasTexture);
    GlowMID->SetTextureParameterValue(TEXT("CLAtlas"),AtlasTexture);
    ReceiverMID->SetTextureParameterValue(TEXT("CLField"),FieldTexture);
    if (Version>=3) ReceiverMID->SetTextureParameterValue(TEXT("CLFine"),FineTexture);
    if (Version==4) ReceiverMID->SetTextureParameterValue(TEXT("CLWater"),WaterTexture);
    Receivers->SetMaterial(0,ReceiverMID);
    Emitters->SetMaterial(0,GlowMID);
    Vehicles->SetMaterial(0,ReceiverMID);
    VehicleEmitters->SetMaterial(0,GlowMID);
    return true;
}

void ACityLightDistrict::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!State || (State->bFailed && State->Layout==LayoutId())) return;
    const float Period=1.f/FMath::Clamp(UpdatesPerSecond,1.f,60.f);
    if (!FMath::IsNearlyEqual(Period,GetActorTickInterval())) SetActorTickInterval(Period);
    if (bDrive && LayoutId()==0)
    {
        CarX-=3.5f*DeltaSeconds;
        if (CarX<-5.f) CarX=27.f;
    }
    Refresh(DeltaSeconds);
}

void ACityLightDistrict::InvalidateLighting()
{
    if (State) State->bDirty=true;
}

void ACityLightDistrict::Refresh(float Elapsed)
{
    TRACE_CPUPROFILER_EVENT_SCOPE(CityLight_Update);
    if (State->Layout!=LayoutId()) ResetLayout();
    FCityLightRuntime& R=*State;
    const FVector Origin=GetActorLocation();
    if (!GetActorQuat().IsIdentity() || !GetActorScale3D().Equals(FVector::OneVector))
    {
        UE_LOG(LogCityLight,Error,TEXT("CityLight requires identity rotation and unit scale."));
        R.bFailed=true;
        return;
    }
    FVector Camera=Origin+(R.Layout==7 ? VectorOf(cl::nightView(0).eye)*100.0 : FVector(0,-40,155));
    FRotator Look;
    if (APlayerController* PC=GetWorld()->GetFirstPlayerController())
        PC->GetPlayerViewPoint(Camera,Look);
    const FVector Eye=(Camera-Origin)*.01;
    const cl::V E(float(Eye.X),float(Eye.Y),float(Eye.Z));
    const int32 K=Budget==ECityBudget::Four?4:(Budget==ECityBudget::Two?2:1);
    const int32 Mask=1|(int32(bStreetlights)<<cl::Streetlight)|(int32(bSigns)<<cl::Ad)|
                     (int32(bNeon)<<cl::Neon)|(int32(bVehicleLights)<<cl::Car);
    const int32 CommonFlags=(bSeamReduction?cl::Shared:0)|(bOcclusion?cl::Shadows:0)|(bPatternReflections?cl::Details:0);
    const int32 Flags=CommonFlags|(bUseV3?(cl::Oriented|cl::Layers|cl::Cached|(bFineShadows?cl::FineShadows:0)):0);
    const FLinearColor Climate(FMath::Clamp(Daylight,0.f,1.f), FMath::Clamp(Wetness,0.f,1.f),
                               FMath::Clamp(Exposure,.01f,4.f), 1.f);
    const bool bInitial=R.Items.IsEmpty();
    const int32 Version=bUseV3?(bUseWaterV4?4:3):2;
    const bool bStable=bStabilizeNight && R.Layout==7 && Version==4;
    const bool bChanged=bStable!=(R.Motion.Get()!=nullptr);
    if (bChanged)
    {
        WaterTexture=nullptr;
        if (bStable) R.Motion=MakeUnique<cl::Stability>();
        else R.Motion.Reset();
    }
    // ApplyShot explicitly invalidates even short cuts. Also handle teleports
    // from a custom controller without blending unrelated camera histories.
    const bool bCut=bStable && (Eye-R.LastEye).SizeSquared()>1.0;
    const bool bReset=R.bDirty || bInitial || bChanged || bCut || K!=R.K || Mask!=R.Mask || Picker!=R.Method ||
                      Flags!=R.Flags || !R.Climate.Equals(Climate) || !Origin.Equals(R.LastOrigin,.01);
    const bool bMoved=!Eye.Equals(R.LastEye,bStable?.0001:.01);
    const bool bRebind=bChanged || K!=R.K || Version!=R.BoundVersion;
    const bool bUpdateLighting=bReset || bMoved || (bStable && R.Motion->pending) ||
                               (R.Layout!=7 && !FMath::IsNearlyEqual(CarX,R.LastCar));
    if (!bRebind && !bUpdateLighting) return;
    if (bRebind && !BindMaterials(K,Version)) { R.bFailed=true; return; }
    R.BoundVersion=Version;
    for (UMaterialInstanceDynamic* MID : {ReceiverMID.Get(),GlowMID.Get()})
    {
        MID->SetVectorParameterValue(TEXT("CLOrigin"),AsColor(Origin));
        MID->SetVectorParameterValue(TEXT("CLCamera"),AsColor(Eye));
        MID->SetVectorParameterValue(TEXT("CLClimate"),Climate);
    }
    // A V3/V4 comparison alone reuses the same slots, visibility and light field.
    if (!bUpdateLighting) return;

    cl::Scene& S=R.Scene;
    S.count=0; S.n=0; S.hullCount=0; S.overflow=false;
    Populate(S);
    S.configure(Climate.R,Mask);
    if (S.overflow || !S.count || (!bInitial && S.count!=R.Items.Num()))
    {
        UE_LOG(LogCityLight,Error,TEXT("Invalid district size, overflow or changed instance count."));
        R.bFailed=true; return;
    }
    if (!bUseV3 && R.Layout>=3)
    {
        // The previous receiver model assumed vertical emitters. Keep the actual
        // geometry and sign colors unchanged to isolate the projection error.
        for (int32 I=0; I<S.n; ++I)
        {
            cl::Light& L=S.lights[I];
            if (L.tile>=0) L.axis=cl::V(0,0,L.height*(L.tile>=16?3.2f/6.82f:.463f));
        }
    }
    R.FX.update(S,E,K,Climate.G,Climate.R,static_cast<cl::Strategy>(Picker),Flags,bReset,true,
                R.Motion.Get(),Elapsed);
    if (bUseV3)
    {
        R.Vis.update(S,R.FX,E,K,R.Motion.Get());
        // Unused rows cannot be sampled because Visibility::write remaps the
        // current tile set. Unchanged data remains allocated across frames.
        if (R.Vis.dirtyRows>0)
            SendPixels(FineTexture.Get(),MakeShared<FCLFineUpload,ESPMode::ThreadSafe>(R.Vis));
    }
    if (bInitial || R.FX.fieldDirty)
    {
        const auto FieldUpload=MakeShared<FCLUpload,ESPMode::ThreadSafe>(FieldWidth,FieldHeight);
        FieldUpload->Write(0,R.FX.field,FieldWidth*FieldHeight);
        SendPixels(FieldTexture.Get(),FieldUpload);
    }
    UInstancedStaticMeshComponent* Meshes[]={Receivers.Get(),Vehicles.Get(),Emitters.Get(),VehicleEmitters.Get()};
    const auto BatchOf=[](const cl::Block& B) { return (B.kind>=cl::Glow?2:0)+(B.group==cl::Car?1:0); };
    if (bInitial)
    {
        R.Items.SetNum(S.count);
        // Place receiver records together so a camera-only refresh skips all emitters.
        int32 Record=0;
        for (int32 Pass=0; Pass<4; ++Pass)
        {
            UInstancedStaticMeshComponent* Mesh=Meshes[Pass];
            for (int32 I=0; I<S.count; ++I)
            {
                const cl::Block& B=S.blocks[I];
                if (BatchOf(B)!=Pass) continue;
                FCLInstance& Item=R.Items[I];
                Item.MeshId=Mesh->AddInstance(PoseOf(B));
                if (Item.MeshId==INDEX_NONE)
                {
                    UE_LOG(LogCityLight,Error,TEXT("Failed to create instance %d."),I);
                    R.bFailed=true; return;
                }
                Item.Kind=B.kind;
                Item.Batch=Pass;
                Item.Record=Record++;
                Item.Remember(B);
                Mesh->SetCustomDataValue(Item.MeshId,0,float(Item.Record%64),false);
                Mesh->SetCustomDataValue(Item.MeshId,1,float(Item.Record/64),false);
            }
            Mesh->MarkRenderStateDirty();
            if (Pass==1) R.Receivers=Record;
        }
    }
    const int32 N=bReset?S.count:R.Receivers;
    // Keep the last partially filled scanline intact by rewriting any emitters on it.
    const int32 Rows=FMath::DivideAndRoundUp(N,64);
    const auto Upload=MakeShared<FCLUpload,ESPMode::ThreadSafe>(cl::TextureWidth,Rows);
    bool Changed[4]={};
    for (int32 I=0; I<S.count; ++I)
    {
        FCLInstance& Item=R.Items[I];
        const cl::Block& B=S.blocks[I];
        if (Item.Kind!=B.kind || Item.Batch!=BatchOf(B))
        {
            UE_LOG(LogCityLight,Error,TEXT("Changed surface type at record %d; respawn the district."),I);
            R.bFailed=true; return;
        }
        const bool bGlow=B.kind>=cl::Glow;
        if (Item.Moved(B))
        {
            UInstancedStaticMeshComponent* Mesh=Meshes[Item.Batch];
            Mesh->UpdateInstanceTransform(Item.MeshId,PoseOf(B),false,false,true);
            Item.Remember(B);
            Changed[Item.Batch]=true;
        }
        if (Item.Record>=Rows*64) continue;
        cl::Pixel Packed[cl::Stride]={};
        if (bGlow || bUseV3) R.Vis.write(Packed,S,R.FX,I,K);
        else R.FX.write(Packed,S,I,K);
        if (!bGlow && bUseV3 && K==4)
        {
            for (int32 Slot=2; Slot<4; ++Slot)
            {
                const float Token=Packed[2+3*Slot].w;
                if (Token>=0.f || Token < -18.f) continue;
                const int32 Id=R.FX.rec[I].pick.id[Slot];
                const int32 SourceRecord=R.Items[S.lights[Id].emitter].Record;
                Packed[3+3*Slot].rgb.x=float(SourceRecord%64);
                Packed[3+3*Slot].rgb.y=float(SourceRecord/64);
            }
        }
        const int32 Texels=bGlow?(B.tile>=0?4:1):(bUseV3?cl::Stride:2+3*K);
        Upload->Write(Item.Record,Packed,Texels);
    }
    for(int32 I=0; I<4; ++I) if(Changed[I]) Meshes[I]->MarkRenderStateDirty();
    if (Rows>0) SendPixels(Table.Get(),Upload);
    R.bDirty=false; R.Method=Picker; R.K=K; R.LastEye=Eye; R.LastOrigin=Origin;
    R.Mask=Mask; R.Flags=Flags; R.Climate=Climate; R.LastCar=CarX;
}
