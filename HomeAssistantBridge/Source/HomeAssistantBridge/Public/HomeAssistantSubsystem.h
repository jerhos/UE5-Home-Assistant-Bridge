#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "TimerManager.h"
#include "Interfaces/IHttpRequest.h"
#include "HomeAssistantSubsystem.generated.h"

class FJsonObject;
class FJsonValue;
class IWebSocket;

UENUM(BlueprintType)
enum class EHomeAssistantConnectionState : uint8
{
    Disconnected,
    Connecting,
    Authenticating,
    Ready
};

USTRUCT(BlueprintType)
struct FHAFanState
{
    GENERATED_BODY()

    UPROPERTY(BlueprintReadOnly) FString EntityId;
    UPROPERTY(BlueprintReadOnly) bool    bIsOn   = false;
    UPROPERTY(BlueprintReadOnly) int32   Percent = 0;
    UPROPERTY(BlueprintReadOnly) bool    bKnown  = false;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FHAConnectionStateChanged,
    EHomeAssistantConnectionState, NewState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FHAEntityStateChanged,
    const FString&, EntityId,
    const FString&, OldState,
    const FString&, NewState,
    const FString&, AttributesJson);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FHAFanStateChanged,
    const FString&, EntityId,
    int32, Percent,
    bool, bIsOn);

// Legacy - fires only for the default fan
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FHAFanChanged,
    int32, Percent,
    bool, bIsOn);

UCLASS(BlueprintType)
class HOMEASSISTANTBRIDGE_API UHomeAssistantSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()

public:
    // USubsystem
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    // Connection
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

    // Entity tracking - which fans get cached and broadcast
    UFUNCTION(BlueprintCallable, Category="HomeAssistant|Fan")
    void TrackFan(const FString& EntityId);

    UFUNCTION(BlueprintCallable, Category="HomeAssistant|Fan")
    void UntrackFan(const FString& EntityId);

    UFUNCTION(BlueprintCallable, Category="HomeAssistant|Fan")
    void ClearTrackedFans();

    // Commands by entity
    UFUNCTION(BlueprintCallable, Category="HomeAssistant|Fan")
    void SetFanPercentageById(const FString& EntityId, int32 Percent);

    UFUNCTION(BlueprintCallable, Category="HomeAssistant|Fan")
    void TurnFanOn(const FString& EntityId);

    UFUNCTION(BlueprintCallable, Category="HomeAssistant|Fan")
    void TurnFanOff(const FString& EntityId);

    void CallService(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body);

    // Cached state
    UFUNCTION(BlueprintPure, Category="HomeAssistant|Fan")
    bool GetFanState(const FString& EntityId, FHAFanState& OutState) const;

    UFUNCTION(BlueprintPure, Category="HomeAssistant|Fan")
    int32 GetFanPercentageById(const FString& EntityId) const;

    UFUNCTION(BlueprintPure, Category="HomeAssistant|Fan")
    bool IsFanOnById(const FString& EntityId) const;

    UPROPERTY(BlueprintAssignable, Category="HomeAssistant|Fan")
    FHAFanStateChanged OnFanStateChanged;

    // Legacy (default fan)
    UFUNCTION(BlueprintCallable, Category="HomeAssistant|Fan")
    void SetFanPercentage(int32 Percent);

    UFUNCTION(BlueprintPure, Category="HomeAssistant|Fan")
    int32 GetFanPercentage() const;

    UFUNCTION(BlueprintPure, Category="HomeAssistant|Fan")
    bool IsFanOn() const;

    UPROPERTY(BlueprintAssignable, Category="HomeAssistant|Fan")
    FHAFanChanged OnFanChanged;

private:
    using FWsResultCallback = TFunction<void(bool /*bSuccess*/, const TSharedPtr<FJsonObject>& /*Message*/)>;

    //void CallServiceHttp(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body);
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

    // Fan state
    void RequestInitialStates();
    void ApplyInitialStates(const TArray<TSharedPtr<FJsonValue>>& States);
    void UpdateFanFromState(const TSharedPtr<FJsonObject>& StateObj);
    bool IsTracked(const FString& EntityId) const;

    void TurnOffConfiguredFansBlocking();
    TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> CallServiceHttp(const FString& Domain, const FString& Service, const TSharedRef<FJsonObject>& Body);

    static FString BuildWebSocketUrl(const FString& BaseUrl);

    TSet<FString> TrackedFans;
    TMap<FString, FHAFanState> FanStates;

    TSharedPtr<IWebSocket> Socket;
    EHomeAssistantConnectionState ConnectionState = EHomeAssistantConnectionState::Disconnected;

    int32 NextMessageId = 1;
    int32 EventSubscriptionId = 0;
    bool bWantConnection = false;
    TMap<int32, FWsResultCallback> PendingResults;
    FTimerHandle ReconnectTimer;
};