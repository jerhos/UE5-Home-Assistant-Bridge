#include "FanRigSubsystem.h"
#include "HomeAssistantSubsystem.h"
#include "HomeAssistantSettings.h"
#include "Engine/World.h"
#include "Engine/GameInstance.h"
#include "TimerManager.h"

DEFINE_LOG_CATEGORY_STATIC(LogFanRig, Log, All);

namespace
{
    constexpr float OffThreshold = 0.01f;
}

#pragma region Lifecycle
bool UFanRigSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
    if (!Super::ShouldCreateSubsystem(Outer))
    {
        return false;
    }

    // Game and PIE worlds only
    const UWorld* World = Cast<UWorld>(Outer);
    return World && World->IsGameWorld();
}

void UFanRigSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
}

void UFanRigSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
    Super::OnWorldBeginPlay(InWorld);
    ReloadConfig();

    if (UWorld* World = GetWorld())
    {
        LastWindTickTime = FPlatformTime::Seconds();
        World->GetTimerManager().SetTimer(WindTimer, this, &UFanRigSubsystem::WindTick, 1.f / GetDefault<UHomeAssistantSettings>()->WindUpdateRateHz, true);
    }

}

void UFanRigSubsystem::Deinitialize()
{
    UE_LOG(LogFanRig, Log, TEXT("Deinitialize: HA subsystem %s, fans configured: %d"), GetHA() ? TEXT("available") : TEXT("gone"), GetDefault<UHomeAssistantSettings>()->Fans.Num());
    
    if (UWorld* World = GetWorld())
    {
        World->GetTimerManager().ClearTimer(WindTimer);

        for (auto& Pair : PulseTimers)
        {
            World->GetTimerManager().ClearTimer(Pair.Value);
        }
    }
    PulseTimers.Reset();
    bWindActive = false;

    if (GetDefault<UHomeAssistantSettings>()->bTurnOffFansOnShutdown)
    {
        StopAll();
    }

    Super::Deinitialize();
}
#pragma endregion Lifecycle

#pragma region Config
void UFanRigSubsystem::ReloadConfig()
{
    ValidateConfig();

    UHomeAssistantSubsystem* HA = GetHA();
    if (!HA)
    {
        UE_LOG(LogFanRig, Warning, TEXT("ReloadConfig: HomeAssistantSubsystem not available."));
        return;
    }

    const UHomeAssistantSettings* Settings = GetDefault<UHomeAssistantSettings>();

    TSet<FString> Wanted;
    for (const FHAFanConfig& Cfg : Settings->Fans)
    {
        if (!Cfg.EntityId.IsEmpty())
        {
            Wanted.Add(Cfg.EntityId);
        }
    }

    for (const FString& Old : TrackedEntities)
    {
        if (!Wanted.Contains(Old) && Old != Settings->DefaultFanEntityId)
        {
            HA->UntrackFan(Old);
        }
    }

    for (const FString& EntityId : Wanted)
    {
        HA->TrackFan(EntityId);
    }

    TrackedEntities = MoveTemp(Wanted);

    UE_LOG(LogFanRig, Log, TEXT("Fan rig loaded: %d fan(s) configured."), Settings->Fans.Num());
}

TArray<FName> UFanRigSubsystem::GetFanIds() const
{
    TArray<FName> Ids;
    for (const FHAFanConfig& Cfg : GetDefault<UHomeAssistantSettings>()->Fans)
    {
        Ids.Add(Cfg.Id);
    }
    return Ids;
}

bool UFanRigSubsystem::GetFanConfig(FName FanId, FHAFanConfig& OutConfig) const
{
    if (const FHAFanConfig* Cfg = FindConfig(FanId))
    {
        OutConfig = *Cfg;
        return true;
    }
    OutConfig = FHAFanConfig();
    return false;
}

const FHAFanConfig* UFanRigSubsystem::FindConfig(FName FanId) const
{
    return GetDefault<UHomeAssistantSettings>()->Fans.FindByPredicate(
        [FanId](const FHAFanConfig& Cfg) { return Cfg.Id == FanId; });
}

UHomeAssistantSubsystem* UFanRigSubsystem::GetHA() const
{
    const UWorld* World = GetWorld();
    UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
    return GI ? GI->GetSubsystem<UHomeAssistantSubsystem>() : nullptr;
}

void UFanRigSubsystem::ValidateConfig() const
{
    TSet<FName> SeenIds;
    TSet<FString> SeenEntities;

    for (const FHAFanConfig& Cfg : GetDefault<UHomeAssistantSettings>()->Fans)
    {
        if (Cfg.Id.IsNone())
        {
            UE_LOG(LogFanRig, Warning, TEXT("Fan with entity '%s' has no Id."), *Cfg.EntityId);
        }
        else if (SeenIds.Contains(Cfg.Id))
        {
            UE_LOG(LogFanRig, Warning, TEXT("Duplicate fan Id '%s'. Only the first entry is used."), *Cfg.Id.ToString());
        }
        SeenIds.Add(Cfg.Id);

        if (Cfg.EntityId.IsEmpty())
        {
            UE_LOG(LogFanRig, Warning, TEXT("Fan '%s' has an empty EntityId."), *Cfg.Id.ToString());
        }
        else if (SeenEntities.Contains(Cfg.EntityId))
        {
            UE_LOG(LogFanRig, Warning, TEXT("Entity '%s' is used by more than one fan."), *Cfg.EntityId);
        }
        SeenEntities.Add(Cfg.EntityId);

        if (Cfg.MinPercent > Cfg.MaxPercent)
        {
            UE_LOG(LogFanRig, Warning, TEXT("Fan '%s': MinPercent (%.0f) is greater than MaxPercent (%.0f)."),
                *Cfg.Id.ToString(), Cfg.MinPercent, Cfg.MaxPercent);
        }
    }
}
#pragma endregion Config

#pragma region Control
void UFanRigSubsystem::SetFanRaw(FName FanId, int32 Percent)
{
    bWindActive = false;
    const FHAFanConfig* Cfg = FindConfig(FanId);
    if (!Cfg)
    {
        UE_LOG(LogFanRig, Warning, TEXT("SetFanRaw: unknown fan '%s'."), *FanId.ToString());
        return;
    }

    CancelPulse(FanId);
    SendPercent(*Cfg, FMath::Clamp(Percent, 0, 100));
}

void UFanRigSubsystem::SetFanNormalized(FName FanId, float Intensity01)
{
    bWindActive = false;
    const FHAFanConfig* Cfg = FindConfig(FanId);
    if (!Cfg)
    {
        UE_LOG(LogFanRig, Warning, TEXT("SetFanNormalized: unknown fan '%s'."), *FanId.ToString());
        return;
    }

    CancelPulse(FanId);
    SendPercent(*Cfg, NormalizedToPercent(*Cfg, Intensity01));
}

void UFanRigSubsystem::SetAllNormalized(float Intensity01)
{
    bWindActive = false;
    for (const FHAFanConfig& Cfg : GetDefault<UHomeAssistantSettings>()->Fans)
    {
        CancelPulse(Cfg.Id);
        SendPercent(Cfg, NormalizedToPercent(Cfg, Intensity01));
    }
}

void UFanRigSubsystem::StopFan(FName FanId)
{
    const FHAFanConfig* Cfg = FindConfig(FanId);
    if (!Cfg)
    {
        return;
    }

    CancelPulse(FanId);
    SendPercent(*Cfg, 0);
}

void UFanRigSubsystem::StopAll()
{
    bWindActive = false;
    bYawInitialized = false;
    LastSendTime.Reset();
    CurrentIntensity.Reset();
    for (const FHAFanConfig& Cfg : GetDefault<UHomeAssistantSettings>()->Fans)
    {
        CancelPulse(Cfg.Id);
        SendPercent(Cfg, 0);
    }
}

void UFanRigSubsystem::PulseFan(FName FanId, float Intensity01, float DurationSeconds)
{
    bWindActive = false;
    const FHAFanConfig* Cfg = FindConfig(FanId);
    UWorld* World = GetWorld();
    if (!Cfg || !World)
    {
        UE_LOG(LogFanRig, Warning, TEXT("PulseFan: unknown fan '%s'."), *FanId.ToString());
        return;
    }

    CancelPulse(FanId);
    SendPercent(*Cfg, NormalizedToPercent(*Cfg, Intensity01));

    FTimerHandle& Handle = PulseTimers.FindOrAdd(FanId);
    World->GetTimerManager().SetTimer(
        Handle,
        FTimerDelegate::CreateWeakLambda(this, [this, FanId]() { StopFan(FanId); }),
        FMath::Max(DurationSeconds, 0.1f),
        false);
}

int32 UFanRigSubsystem::GetLastSentPercent(FName FanId) const
{
    const int32* Found = LastSent.Find(FanId);
    return Found ? *Found : -1;
}

void UFanRigSubsystem::CancelPulse(FName FanId)
{
    if (FTimerHandle* Handle = PulseTimers.Find(FanId))
    {
        if (UWorld* World = GetWorld())
        {
            World->GetTimerManager().ClearTimer(*Handle);
        }
    }
}
#pragma endregion Control

#pragma region Dispatch
int32 UFanRigSubsystem::NormalizedToPercent(const FHAFanConfig& Cfg, float Intensity01)
{
    if (Intensity01 <= OffThreshold)
    {
        return 0;
    }

    const float Min = FMath::Clamp(Cfg.MinPercent, 0.f, 100.f);
    const float Max = FMath::Max(Min, FMath::Clamp(Cfg.MaxPercent, 0.f, 100.f));
    const float T = FMath::Clamp(Intensity01, 0.f, 1.f);

    float Percent = FMath::Lerp(Min, Max, T) * FMath::Max(Cfg.Gain, 0.f);
    Percent = FMath::Clamp(Percent, Min, Max);

    // Snap to the entity's step so HA doesn't do the rounding.
    const float Step = FMath::Max(Cfg.PercentStep, 1.f);
    Percent = FMath::RoundToFloat(Percent / Step) * Step;

    return FMath::Clamp(FMath::RoundToInt(Percent), 1, 100);
}

void UFanRigSubsystem::SendPercent(const FHAFanConfig& Cfg, int32 Percent)
{
    UHomeAssistantSubsystem* HA = GetHA();
    if (!HA || Cfg.EntityId.IsEmpty())
    {
        return;
    }

    if (Percent <= 0)
    {
        HA->TurnFanOff(Cfg.EntityId);
        Percent = 0;
    }
    else
    {
        HA->SetFanPercentageById(Cfg.EntityId, Percent);
    }

    LastSent.Add(Cfg.Id, Percent);
}
#pragma endregion Dispatch

#pragma region Windsystem
void UFanRigSubsystem::SetWind(float WindYawDeg, float Intensity01, float RigYawDeg)
{
    WindYaw = WindYawDeg;
    WindIntensity = FMath::Clamp(Intensity01, 0.f, 1.f);
    RigYaw = RigYawDeg;
    LastWindTime = FPlatformTime::Seconds();

    if (!bWindActive)
    {
        bYawInitialized = false;
    }
    bWindActive = true;
}

void UFanRigSubsystem::StopWindControl()
{
    StopAll();
}

float UFanRigSubsystem::GetFanIntensity(FName FanId) const
{
    const float* Found = CurrentIntensity.Find(FanId);
    return Found ? *Found : 0.f;
}

void UFanRigSubsystem::WindTick()
{
    if (!bWindActive)
    {
        return;
    }

    UHomeAssistantSubsystem* HA = GetHA();
    if (!HA || !HA->IsWebSocketReady())
    {
        return;
    }

    const UHomeAssistantSettings* S = GetDefault<UHomeAssistantSettings>();
    const double Now = FPlatformTime::Seconds();
    const float Dt = FMath::Clamp(static_cast<float>(Now - LastWindTickTime), 0.f, 0.5f);
    LastWindTickTime = Now;

    const bool bStale = (Now - LastWindTime) > S->WindStaleTimeoutSeconds;
    const float Intensity = bStale ? 0.f : WindIntensity;

    // Direction the wind comes from, relative to the user's front (0 = front, 90 = right)
    const float FromYaw = S->bWindDirectionIsFrom ? WindYaw : WindYaw + 180.f;
    const float RelYaw = FRotator::NormalizeAxis(FromYaw - RigYaw);

    if (!bYawInitialized)
    {
        SmoothedRelYaw = RelYaw;
        bYawInitialized = true;
    }
    else
    {
        const float Diff = FRotator::NormalizeAxis(RelYaw - SmoothedRelYaw);
        const float MaxStep = S->MaxDirectionRateDegPerSecond * Dt;
        const float Step = (S->MaxDirectionRateDegPerSecond > 0.f) ? FMath::Clamp(Diff, -MaxStep, MaxStep) : Diff;
        SmoothedRelYaw = FRotator::NormalizeAxis(SmoothedRelYaw + Step);
    }

    for (const FHAFanConfig& Cfg : S->Fans)
    {
        const float Delta = FRotator::NormalizeAxis(SmoothedRelYaw - Cfg.YawDeg);
        const float C = FMath::Cos(FMath::DegreesToRadians(Delta));
        const float Alignment = C > 0.f ? FMath::Pow(C, S->DirectionSharpness) : 0.f;
        const float Target = Intensity * Alignment;

        // Ramp (fans have inertia, gusts are noisy)
        float& Current = CurrentIntensity.FindOrAdd(Cfg.Id);
        const float Rate = Target > Current ? S->RampUpPerSecond : S->RampDownPerSecond;
        Current = FMath::FInterpConstantTo(Current, Target, Dt, Rate);

        const int32 Percent = NormalizedToPercent(Cfg, Current);
        const int32* Last = LastSent.Find(Cfg.Id);
        const int32 Prev = Last ? *Last : -1;

        const bool bChanged = Percent != Prev;
        const bool bOffEdge = (Percent == 0) != (Prev <= 0);
        const bool bSettled = FMath::IsNearlyEqual(Current, Target, 0.01f);
        const bool bBigStep = FMath::Abs(Percent - Prev) >= S->DeadbandPercent;
        const bool bRateOk  = bOffEdge || (Now - LastSendTime.FindRef(Cfg.Id)) >= S->MinCommandIntervalSeconds;

        if (bChanged && bRateOk && (Prev < 0 || bOffEdge || bSettled || bBigStep))
        {
            SendPercent(Cfg, Percent);
            LastSendTime.Add(Cfg.Id, Now);
        }
    }
}
#pragma endregion Windsystem