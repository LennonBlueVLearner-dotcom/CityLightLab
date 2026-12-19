#pragma once
#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "CityLightLabMode.generated.h"

class ACameraActor;
class ACityLightDistrict;

UCLASS()
class ACityLightLabMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    ACityLightLabMode();
    virtual void StartPlay() override;
    virtual void Tick(float DeltaSeconds) override;
private:
    UPROPERTY(Transient)
    TObjectPtr<ACityLightDistrict> District;
    UPROPERTY(Transient)
    TObjectPtr<ACameraActor> Camera;
    int32 Shot=0;
    bool bLastTouch=false;
    int32 LastLayout=INDEX_NONE;
    void ApplyShot();
};
