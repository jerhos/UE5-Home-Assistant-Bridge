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
}

void UFanRigSubsystem::Deinitialize()
{
    // Shut all fans off, otherwise they'll keep spinning
    StopAll();

    if (UWorld* World = GetWorld())
    {
        for (auto& Pair : PulseTimers)
        {
            World->GetTimerManager().ClearTimer(Pair.Value);
        }
    }
    PulseTimers.Reset();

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
    for (const FHAFanConfig& Cfg : GetDefault<UHomeAssistantSettings>()->Fans)
    {
        CancelPulse(Cfg.Id);
        SendPercent(Cfg, 0);
    }
}

void UFanRigSubsystem::PulseFan(FName FanId, float Intensity01, float DurationSeconds)
{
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