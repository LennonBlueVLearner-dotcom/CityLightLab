#include "CityLightLabMode.h"
#include "CityLightDistrict.h"
#include "CLNight.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Modules/ModuleManager.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FDefaultGameModuleImpl, CityLightLab, "CityLightLab");

ACityLightLabMode::ACityLightLabMode()
{
    DefaultPawnClass=nullptr;
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.bStartWithTickEnabled=true;
}

void ACityLightLabMode::ApplyShot()
{
    static const FVector Locations[]={{0,-40,155},{520,527,136},{300,-317,104},{180,72,128},
                                      {830,-536,155},{0,-40,155},{0,-40,155},{0,-40,155},{0,0,155},
                                      {500,-325,250},{0,0,155},{0,0,155},{0,-40,155},{0,0,155}};
    static const FRotator Angles[]={{4,0,0},{0,31,0},{-12,-13,0},{-10,-5,0},{4,-33,0},
                                    {-10,0,0},{-26,-23,0},{-23,22,0},{-5,0,0},
                                    {-20,10,0},{-23,0,0},{-19,0,0},{-26,0,0},{-18,0,0}};
    static const float Fields[]={78,87,83,75,89,78,39,35,88,79,35,53,67,75};
    static_assert(UE_ARRAY_COUNT(Locations)==UE_ARRAY_COUNT(Angles) &&
                  UE_ARRAY_COUNT(Locations)==UE_ARRAY_COUNT(Fields), "Missing camera preset");
    if (LastLayout==7)
    {
        static_assert(cl::NightViewCount>=2, "Night needs a street and a low camera");
        const cl::NightView View=cl::nightView(Shot);
        const FVector Local(View.eye.x,View.eye.y,View.eye.z);
        Camera->SetActorLocationAndRotation(District->GetActorLocation()+Local*100.0,
                                            FRotator(View.pitch,View.yaw,0));
        Camera->GetCameraComponent()->SetFieldOfView(View.fov);
    }
    else
    {
        Camera->SetActorLocationAndRotation(Locations[Shot],Angles[Shot]);
        Camera->GetCameraComponent()->SetFieldOfView(Fields[Shot]);
    }
    Camera->GetCameraComponent()->bConstrainAspectRatio=false;
    if (District) District->InvalidateLighting();
}

void ACityLightLabMode::StartPlay()
{
    Super::StartPlay();
    if(GetNetMode()==NM_DedicatedServer) return;
    Camera=GetWorld()->SpawnActor<ACameraActor>();
    if(!Camera) return;
    // Choose the layout before BeginPlay allocates and populates its instances.
    District=GetWorld()->SpawnActorDeferred<ACityLightDistrict>(
        ACityLightDistrict::StaticClass(),FTransform::Identity);
    if(!District) return;
    District->PanelDemo=ECityPanelDemo::Night;
    LastLayout=District->LayoutId();
    Shot=0;
    ApplyShot();
    if(APlayerController* PC=GetWorld()->GetFirstPlayerController())
    {
        PC->bAutoManageActiveCameraTarget=false;
        PC->SetViewTarget(Camera);
    }
    District->FinishSpawning(FTransform::Identity);
}

void ACityLightLabMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    APlayerController* PC=GetWorld()->GetFirstPlayerController();
    if(!PC || !Camera || !District) return;
    auto Key=[PC](FKey K) { return PC->WasInputKeyJustPressed(K); };
    float TouchX=0.f, TouchY=0.f;
    bool bTouch=false;
    PC->GetInputTouchState(ETouchIndex::Touch1,TouchX,TouchY,bTouch);
    int32 Width=0, Height=0;
    PC->GetViewportSize(Width,Height);
    const int32 Tap=(bTouch&&!bLastTouch&&Width>0&&Height>0)
        ?FMath::Clamp(int32(TouchX*4.f/Width),0,3)+(TouchY<Height*.5f?0:4):-1;
    bLastTouch=bTouch;
    if(Key(EKeys::One) || Tap==0) District->bStreetlights=!District->bStreetlights;
    if(Key(EKeys::Two) || Tap==1) District->bSigns=!District->bSigns;
    if(Key(EKeys::Three) || Tap==2) District->bNeon=!District->bNeon;
    if(Key(EKeys::Four) || Tap==3) District->bVehicleLights=!District->bVehicleLights;
    if(Key(EKeys::D) || Tap==4) District->Daylight=1.f-District->Daylight;
    if(Key(EKeys::W) || Tap==5) District->Wetness = District->Wetness>0.f ? 0.f : 1.f;
    if(Key(EKeys::L))
        District->Wetness = District->Wetness<.6f ? .6f : (District->Wetness<1.f ? 1.f : 0.f);
    if((Key(EKeys::SpaceBar) || Tap==6) && District->PanelDemo!=ECityPanelDemo::Night)
        District->bDrive=!District->bDrive;
    if(Key(EKeys::B))
    {
        const bool bEnable=!(District->bSeamReduction || District->bOcclusion || District->bPatternReflections);
        District->bSeamReduction=bEnable;
        District->bOcclusion=bEnable;
        District->bPatternReflections=bEnable;
    }
    if(Key(EKeys::T)) District->bUseV3=!District->bUseV3;
    if(Key(EKeys::R))
    {
        District->bUseWaterV4=District->bUseV3 && !District->bUseWaterV4;
        District->bUseV3=true;
    }
    if(Key(EKeys::F)) District->bFineShadows=!District->bFineShadows;
    bool bResetCamera=false;
    auto SetDemo=[this,&bResetCamera](ECityPanelDemo Demo)
    {
        District->PanelDemo=Demo;
        District->bGallery=false;
        District->bBarrier=false;
        bResetCamera=true;
    };
    if(Key(EKeys::Five)) SetDemo(ECityPanelDemo::Tilted);
    if(Key(EKeys::Six)) SetDemo(ECityPanelDemo::Overlapping);
    if(Key(EKeys::Seven)) SetDemo(ECityPanelDemo::ThinPosts);
    if(Key(EKeys::Eight)) SetDemo(ECityPanelDemo::FourLayers);
    if(Key(EKeys::Nine)) SetDemo(ECityPanelDemo::Night);
    if(Key(EKeys::Zero)) SetDemo(ECityPanelDemo::Disabled);
    if(Key(EKeys::G))
    {
        const bool bEnter=District->PanelDemo!=ECityPanelDemo::Disabled || !District->bGallery;
        District->PanelDemo=ECityPanelDemo::Disabled;
        District->bGallery=bEnter;
    }
    if(Key(EKeys::H) && District->bGallery) District->bBarrier=!District->bBarrier;
    if(Key(EKeys::O)) District->bOcclusion=!District->bOcclusion;
    if(Key(EKeys::P)) District->bPatternReflections=!District->bPatternReflections;
    if(Key(EKeys::J)) District->bSeamReduction=!District->bSeamReduction;
    const int32 Layout=District->LayoutId();
    if(bResetCamera || LastLayout!=Layout)
    {
        const bool bBarrierOnly=(Layout==1 && LastLayout==2) || (Layout==2 && LastLayout==1);
        LastLayout=Layout;
        if(!bBarrierOnly)
        {
            Shot=(Layout==0 || Layout==7)?0:8;
            ApplyShot();
        }
    }
    else if(Layout==7)
    {
        const bool bLowCamera=Key(EKeys::Y);
        if(bLowCamera || Key(EKeys::V) || Tap==7)
        {
            Shot=bLowCamera ? (Shot==1 ? 0 : 1) : (Shot+1)%cl::NightViewCount;
            ApplyShot();
        }
    }
    else if(Key(EKeys::Y))
    {
        // Match the V4 reference cameras. Toggling never changes the weather.
        const int32 Close=Layout==0?12:((Layout==4 || Layout==6)?10:(Layout==5?11:13));
        Shot=Shot==Close?(Layout==0?5:8):Close;
        ApplyShot();
    }
    else if(Key(EKeys::V) || Tap==7) { Shot=Shot>=8?0:Shot+1; ApplyShot(); }
    if(Key(EKeys::K)) District->Budget=static_cast<ECityBudget>((int32(District->Budget)+1)%3);
    if(Key(EKeys::M)) District->Picker=static_cast<ECityPicker>((int32(District->Picker)+1)%4);
}
