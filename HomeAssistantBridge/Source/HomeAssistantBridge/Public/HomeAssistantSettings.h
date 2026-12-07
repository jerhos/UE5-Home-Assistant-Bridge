// HomeAssistantSettings.h
#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "HomeAssistantFanConfig.h"
#include "HomeAssistantSettings.generated.h"

UCLASS(Config=Game, meta=(DisplayName="Home Assistant"))
class HOMEASSISTANTBRIDGE_API UHomeAssistantSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UHomeAssistantSettings();

    UPROPERTY(Config, EditAnywhere, Category="Fan Rig")
    TArray<FHAFanConfig> Fans;

    UPROPERTY(Config, EditAnywhere, Category="Connection")
    FString BaseUrl = TEXT("http://homeassistant.local:8123");

    UPROPERTY(Config, EditAnywhere, Category="Connection", meta=(PasswordField=true))
    FString AccessToken;

    UPROPERTY(Config, EditAnywhere, Category="WebSocket")
    bool bAutoConnect = true;

    UPROPERTY(Config, EditAnywhere, Category="WebSocket")
    bool bPreferWebSocket = true;

    UPROPERTY(Config, EditAnywhere, Category="WebSocket")
    bool bAutoReconnect = true;

    UPROPERTY(Config, EditAnywhere, Category="WebSocket", meta=(ClampMin="0.5", EditCondition="bAutoReconnect"))
    float ReconnectDelaySeconds = 5.0f;

    // Legacy
    UPROPERTY(Config, EditAnywhere, Category="Fan")
    FString DefaultFanEntityId = TEXT("fan.living_room_fan");
};