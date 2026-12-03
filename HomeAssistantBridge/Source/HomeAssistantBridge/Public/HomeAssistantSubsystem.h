#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TimerManager.h"
#include "HomeAssistantSubsystem.generated.h"

class FJsonObject;
class IWebSocket;

UENUM(BlueprintType)
enum class EHomeAssistantConnectionState : uint8
{
    Disconnected,
    Connecting,
    Authenticating,
    Ready
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHAConnectionStateChanged,
    EHomeAssistantConnectionState, NewState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHAFanChanged,
    int32, Percent,
    bool, bIsOn);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FHAEntityStateChanged,
    const FString&, EntityId,
    const FString&, OldState,
    const FString&, NewState,
    const FString&, AttributesJson);

UCLASS(BlueprintType)
class HOMEASSISTANTBRIDGE_API UHomeAssistantSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // USubsystem
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    UFUNCTION(BlueprintCallable, Category="HomeAssistant")
    void SetFanPercentage(int32 Percent);

    UFUNCTION(BlueprintCallable, Category="HomeAssistant|WebSocket")
    void Connect();

    UFUNCTION(BlueprintCallable, Category="HomeAssistant|WebSocket")
    void Disconnect();

    UFUNCTION(BlueprintPure, Category="HomeAssistant|WebSocket")
    EHomeAssistantConnectionState GetConnectionState() const { return ConnectionState; }

    UFUNCTION(BlueprintPure, Category="HomeAssistant|WebSocket")
    bool IsWebSocketReady() const { return ConnectionState == EHomeAssistantConnectionState::Ready; }

    UPROPERTY(BlueprintAssignable, Category="HomeAssistant|WebSocket")
    FHAConnectionStateChanged OnConnectionStateChanged;

    UPROPERTY(BlueprintAssignable, Category="HomeAssistant|WebSocket")
    FHAEntityStateChanged OnEntityStateChanged;

    /** Fired when the configured fan entity changes (and once after connecting, with its initial state). */
    UPROPERTY(BlueprintAssignable, Category="HomeAssistant|Fan")
    FHAFanChanged OnFanChanged;

    UFUNCTION(BlueprintPure, Category="HomeAssistant|Fan")
    int32 GetFanPercentage() const { return FanPercentage; }

    UFUNCTION(BlueprintPure, Category="HomeAssistant|Fan")
    bool IsFanOn() const { return bFanOn; }

private:
    using FWsResultCallback = TFunction<void(bool /*bSuccess*/, const TSharedPtr<FJsonObject>& /*Message*/)>;

    void CallService(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body);
    void CallServiceHttp(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body);
    void CallServiceWebSocket(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body);

    // WebSocket
    int32 SendCommand(const TSharedRef<FJsonObject>& Command, FWsResultCallback Callback = nullptr);
    void SendRaw(const TSharedRef<FJsonObject>& Message);
    void SetState(EHomeAssistantConnectionState NewState);
    void DestroySocket();
    void ScheduleReconnect();
    void ClearPending(bool bSuccess);

    void HandleConnected();
    void HandleConnectionError(const FString& Error);
    void HandleClosed(int32 StatusCode, const FString& Reason, bool bWasClean);
    void HandleMessage(const FString& Message);
    void HandleStateChangedEvent(const TSharedPtr<FJsonObject>& Event);

    void UpdateFanFromState(const TSharedPtr<FJsonObject>& StateObj);

    int32 FanPercentage = 0;
    bool bFanOn = false;
    bool bFanStateKnown = false;

    static FString BuildWebSocketUrl(const FString& BaseUrl);

    TSharedPtr<IWebSocket> Socket;
    EHomeAssistantConnectionState ConnectionState = EHomeAssistantConnectionState::Disconnected;

    int32 NextMessageId = 1;
    int32 EventSubscriptionId = 0;
    bool bWantConnection = false;
    TMap<int32, FWsResultCallback> PendingResults;
    FTimerHandle ReconnectTimer;
};