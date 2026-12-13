#pragma once
#include "CoreMinimal.h"
#include "HomeAssistantFanConfig.generated.h"

USTRUCT(BlueprintType)
struct HOMEASSISTANTBRIDGE_API FHAFanConfig
{
    GENERATED_BODY()

    // Unique, logical name ("Front", "RearLeft")
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FName Id;

    // Home Assistant entity ("fan.living_room_fan")
    UPROPERTY(EditAnywhere, BlueprintReadOnly)
    FString EntityId;

    // Position around the user (0 = front, 90 = right)
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="-180", ClampMax="180"))
    float YawDeg = 0.f;

    // Lowest percentage at which the fan is actually felt
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="100"))
    float MinPercent = 20.f;

    // Highest percentage at which the fan change is actually felt
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0", ClampMax="100"))
    float MaxPercent = 100.f;

    // The fans step size in percent
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="1", ClampMax="100"))
    float PercentStep = 1.f;

    // Output scaling
    UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0"))
    float Gain = 1.f;
};