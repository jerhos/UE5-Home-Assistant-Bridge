#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "HomeAssistantFanConfig.h"
#include "FanRigSubsystem.generated.h"

class UHomeAssistantSubsystem;

UCLASS(BlueprintType)
class HOMEASSISTANTBRIDGE_API UFanRigSubsystem : public UWorldSubsystem
{
    GENERATED_BODY()

public:
    // USubsystem / UWorldSubsystem
    virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void OnWorldBeginPlay(UWorld& InWorld) override;
    virtual void Deinitialize() override;

    // Rig description
    UFUNCTION(BlueprintCallable, Category="FanRig")
    void ReloadConfig();

    UFUNCTION(BlueprintPure, Category="FanRig")
    TArray<FName> GetFanIds() const;

    UFUNCTION(BlueprintPure, Category="FanRig")
    bool GetFanConfig(FName FanId, FHAFanConfig& OutConfig) const;

    // Manual control (testing/calibration)
    UFUNCTION(BlueprintCallable, Category="FanRig|Manual")
    void SetFanRaw(FName FanId, int32 Percent);

    // 0..1 through the fan's Min/Max/Step/Gain.
    UFUNCTION(BlueprintCallable, Category="FanRig|Manual")
    void SetFanNormalized(FName FanId, float Intensity01);

    UFUNCTION(BlueprintCallable, Category="FanRig|Manual")
    void SetAllNormalized(float Intensity01);

    UFUNCTION(BlueprintCallable, Category="FanRig|Manual")
    void StopFan(FName FanId);

    UFUNCTION(BlueprintCallable, Category="FanRig|Manual")
    void StopAll();

    // For physical fan identification
    UFUNCTION(BlueprintCallable, Category="FanRig|Manual")
    void PulseFan(FName FanId, float Intensity01 = 0.6f, float DurationSeconds = 1.5f);

    // Feedback; -1 if nothing has been sent yet.
    UFUNCTION(BlueprintPure, Category="FanRig")
    int32 GetLastSentPercent(FName FanId) const;

    // Pushes current wind to other blueprints
    UFUNCTION(BlueprintCallable, Category="FanRig|Wind")
    void SetWind(float WindYawDeg, float Intensity01, float RigYawDeg = 0.f);

    UFUNCTION(BlueprintCallable, Category="FanRig|Wind")
    void StopWindControl();

    UFUNCTION(BlueprintPure, Category="FanRig|Wind")
    float GetFanIntensity(FName FanId) const;

private:
    // 0 -> 0 (off), otherwise Lerp(Min, Max) * Gain
    static int32 NormalizedToPercent(const FHAFanConfig& Cfg, float Intensity01);

    // Single exit point to HA
    void SendPercent(const FHAFanConfig& Cfg, int32 Percent);

    const FHAFanConfig* FindConfig(FName FanId) const;
    UHomeAssistantSubsystem* GetHA() const;
    void ValidateConfig() const;
    void CancelPulse(FName FanId);

    TMap<FName, int32> LastSent;
    TMap<FName, FTimerHandle> PulseTimers;
    TSet<FString> TrackedEntities;

    void WindTick();

    TMap<FName, float> CurrentIntensity;
    FTimerHandle WindTimer;
    float WindYaw = 0.f;
    float WindIntensity = 0.f;
    float RigYaw = 0.f;
    double LastWindTime = 0.0;
    double LastWindTickTime = 0.0;
    bool bWindActive = false;

    float SmoothedRelYaw = 0.f;
    bool bYawInitialized = false;
    TMap<FName, double> LastSendTime;
};