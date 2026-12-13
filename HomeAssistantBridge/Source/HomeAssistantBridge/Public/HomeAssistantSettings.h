// HomeAssistantSettings.h
#pragma once
#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "HomeAssistantFanConfig.h"
#include "HomeAssistantSettings.generated.h"

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Home Assistant"))
class HOMEASSISTANTBRIDGE_API UHomeAssistantSettings : public UDeveloperSettings
{
    GENERATED_BODY()

public:
    UHomeAssistantSettings();

    UPROPERTY(Config, EditAnywhere, Category="Fan Rig", meta=(TitleProperty="Id"))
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
    
    // Flip wind direction by 180 degrees. Useful for different weather plugins
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind")
    bool bWindDirectionIsFrom = false;

    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="1", ClampMax="30"))
    float WindUpdateRateHz = 10.f;
    
    // 1 = broad overlap between neighbouring fans. Higher = sharper directionality
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.5", ClampMax="16"))
    float DirectionSharpness = 1.f;
    
    // Max change of fan intensity (0..1) per second
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.05"))
    float RampUpPerSecond = 1.5f;
    
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.05"))
    float RampDownPerSecond = 0.7f;
    
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0", ClampMax="20"))
    int32 DeadbandPercent = 1;
    
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.5"))
    float WindStaleTimeoutSeconds = 2.f;

    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0"))
    float MaxDirectionRateDegPerSecond = 180.f;   // 0 = unlimited

    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.05"))
    float MinCommandIntervalSeconds = 0.25f;

    // Legacy
    UPROPERTY(Config, EditAnywhere, Category="Fan")
    FString DefaultFanEntityId = TEXT("fan.living_room_fan");
};