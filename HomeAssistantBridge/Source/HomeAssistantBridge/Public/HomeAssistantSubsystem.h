#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HomeAssistantSubsystem.generated.h"

class FJsonObject;

UCLASS()
class HOMEASSISTANTBRIDGE_API UHomeAssistantSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    UFUNCTION(BlueprintCallable, Category="HomeAssistant")
    void SetFanPercentage(int32 Percent);

private:
    void CallService(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body);
};
