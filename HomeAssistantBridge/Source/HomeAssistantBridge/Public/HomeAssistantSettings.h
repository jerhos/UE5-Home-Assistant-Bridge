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
    
    // URL from which Home Assistant is served from
    UPROPERTY(Config, EditAnywhere, Category="Connection")
    FString BaseUrl = TEXT("http://homeassistant.local:8123");
    
    // Access token needed to connect to Home Assistant
    UPROPERTY(Config, EditAnywhere, Category="Connection", meta=(PasswordField=true))
    FString AccessToken;
    
    // Try autoconnect to Home Assistant on start
    UPROPERTY(Config, EditAnywhere, Category="WebSocket")
    bool bAutoConnect = true;
    
    // Prefer web socket over HTTP mode
    UPROPERTY(Config, EditAnywhere, Category="WebSocket")
    bool bPreferWebSocket = true;
    
    // Try reconnect on connection failure
    UPROPERTY(Config, EditAnywhere, Category="WebSocket")
    bool bAutoReconnect = true;
    
    // How long to wait before trying a reconnect
    UPROPERTY(Config, EditAnywhere, Category="WebSocket", meta=(ClampMin="0.5", EditCondition="bAutoReconnect"))
    float ReconnectDelaySeconds = 5.0f;
    
    // Settings for the physical fan rig
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig", meta=(TitleProperty="Id"))
    TArray<FHAFanConfig> Fans;
    
    // Flip wind direction by 180 degrees. Useful for different weather plugins
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind")
    bool bWindDirectionIsFrom = false;

    // Wind update rate in Hz
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="1", ClampMax="30"))
    float WindUpdateRateHz = 10.f;
    
    // How much fans overlap. Higher = sharper directionality
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.5", ClampMax="16"))
    float DirectionSharpness = 1.f;
    
    // Maximum change of fan intensity (0..1) per second upwards
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.05"))
    float RampUpPerSecond = 1.5f;
    
    // Maximum change of fan intensity (0..1) per second downwards
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.05"))
    float RampDownPerSecond = 0.7f;
    
    // Minimum change needed to trigger a speed change in percent
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0", ClampMax="20"))
    int32 DeadbandPercent = 1;

    // Maximum wind direction rate in degrees per second
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0"))
    float MaxDirectionRateDegPerSecond = 180.f;   // 0 = unlimited

    // Minimum Interval before sending a new command to the same fan
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.05"))
    float MinCommandIntervalSeconds = 0.25f;
    
    // How long to wait before shutting down all fans if no wind is detected
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Wind", meta=(ClampMin="0.5"))
    float WindStaleTimeoutSeconds = 2.f;

    // Shut down all fans when the world ends or game exits
    UPROPERTY(Config, EditAnywhere, Category="Fan Rig|Safety")
    bool bTurnOffFansOnShutdown = true;

    // Legacy. Default single fan to use
    UPROPERTY(Config, EditAnywhere, Category="Fan")
    FString DefaultFanEntityId = TEXT("fan.living_room_fan");
};