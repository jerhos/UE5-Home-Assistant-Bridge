#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "HomeAssistantSettings.generated.h"

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Home Assistant"))
class HOMEASSISTANTBRIDGE_API UHomeAssistantSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UHomeAssistantSettings();

    UPROPERTY(Config, EditAnywhere, Category="Connection")
    FString BaseUrl = TEXT("http://homeassistant.local:8123");

    UPROPERTY(Config, EditAnywhere, Category="Connection")
    FString AccessToken;

    // Default: HA demo fan
    UPROPERTY(Config, EditAnywhere, Category="Fan")
    FString FanEntityId = TEXT("fan.living_room_fan");
};