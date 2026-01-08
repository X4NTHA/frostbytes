#include "Subsystems/FrostDirectorSubsystem.h"
#include "Subsystems/DaydreamBridgeSubsystem.h"
#include "OSCManager.h"
#include "TimerManager.h"
#include "Engine/GameInstance.h"

DEFINE_LOG_CATEGORY(LogFrostDirector);

// Gate Cooldown: 5 Seconds
const float UFrostDirectorSubsystem::PROMPT_UPDATE_INTERVAL = 5.0f;

void UFrostDirectorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    // Init Strings
    CurrentSubject = "";
    CurrentAdjectives = "mystical, flowing";
    CurrentMotion = "smooth slow fluid motion";
    CurrentColors = "green light";

    LastSentSubject = "";
    LastSentPrompt = "";

    // Init Gate
    bCanProcessTransition = true;
    PendingBufferedPrompt = "";
    PendingBufferedSteps = 0;

    // Init Floats
    TargetIntensity = 0.f; CurrentIntensity = 0.f;
    TargetHighs = 0.f; CurrentHighs = 0.f;
    TargetMids = 0.f; CurrentMids = 0.f;
    TargetDensity = 0.f; CurrentDensity = 0.f;

    StartOSCListener();
}

void UFrostDirectorSubsystem::Deinitialize()
{
    StopOSCListener();
    if (UGameInstance* GI = GetGameInstance())
    {
        GI->GetTimerManager().ClearTimer(CooldownTimerHandle);
    }
    Super::Deinitialize();
}

void UFrostDirectorSubsystem::Tick(float DeltaTime)
{
    // BASS
    if (TargetIntensity > 0.001f) {
        TargetIntensity -= BASS_DECAY * DeltaTime;
        if (TargetIntensity < 0.f) TargetIntensity = 0.f;
    }
    CurrentIntensity = FMath::FInterpTo(CurrentIntensity, TargetIntensity, DeltaTime, BASS_SMOOTH);
    // Broadcast every frame so materials are smooth
    OnIntensityChanged.Broadcast(CurrentIntensity);

    // HIGHS
    if (TargetHighs > 0.001f) {
        TargetHighs -= HIGHS_DECAY * DeltaTime;
        if (TargetHighs < 0.f) TargetHighs = 0.f;
    }
    CurrentHighs = FMath::FInterpTo(CurrentHighs, TargetHighs, DeltaTime, HIGHS_SMOOTH);
    OnHighsChanged.Broadcast(CurrentHighs);

    // MIDS
    if (TargetMids > 0.001f) {
        TargetMids -= MIDS_DECAY * DeltaTime;
        if (TargetMids < 0.f) TargetMids = 0.f;
    }
    CurrentMids = FMath::FInterpTo(CurrentMids, TargetMids, DeltaTime, MIDS_SMOOTH);
    OnAtmosphereChanged.Broadcast(CurrentMids);

    // DENSITY
    CurrentDensity = FMath::FInterpTo(CurrentDensity, TargetDensity, DeltaTime, WEATHER_SMOOTH);
    OnWeatherChanged.Broadcast(CurrentDensity);
}

void UFrostDirectorSubsystem::OnOSCReceived(const FOSCMessage& Message, const FString& IPAddress, int32 Port)
{
    FOSCAddress Address = UOSCManager::GetOSCMessageAddress(Message);
    FString Path = UOSCManager::GetOSCAddressFullPath(Address);

    if (Path == TEXT("/frost/analysis"))
    {
        float InBass, InMids, InHighs;
        if (UOSCManager::GetFloat(Message, 0, InBass))  TargetIntensity = FMath::Max(TargetIntensity, InBass);
        if (UOSCManager::GetFloat(Message, 1, InMids))  TargetMids = FMath::Max(TargetMids, InMids);
        if (UOSCManager::GetFloat(Message, 2, InHighs)) TargetHighs = FMath::Max(TargetHighs, InHighs);

        // Debug log (useful for testing connection)
        // UE_LOG(LogFrostDirector, VeryVerbose, TEXT("Analysis: B:%.2f M:%.2f H:%.2f"), InBass, InMids, InHighs);

        // Update Adjectives based on Bass
        if (InBass > 0.8f) CurrentAdjectives = "blinding, radiant, high energy";
        else if (InBass < 0.2f) CurrentAdjectives = "dim, shadowy, calm";
        else CurrentAdjectives = "mystical, flowing";

        // Update Colors based on Mids/Highs
        FString ColorBuilder = TEXT("green");
        if (InMids > 0.2f) ColorBuilder += TEXT(" and pink");
        if (InHighs > 0.2f) ColorBuilder += TEXT(" and blue");
        ColorBuilder += TEXT(" light");
        CurrentColors = ColorBuilder;

        // Since Audio changes frequently, check for Gated Updates here
        RequestGatedUpdate(2); // 2 steps for ambient morphs
    }
    else if (Path == TEXT("/frost/density"))
    {
        float InDensity;
        if (UOSCManager::GetFloat(Message, 0, InDensity))
        {
            TargetDensity = InDensity;
            CurrentMotion = (InDensity > 0.5f) ? TEXT("smooth fast fluid motion") : TEXT("smooth slow fluid motion");
        }
    }
    else if (Path == TEXT("/scope/prompt"))
    {
        FString Key;
        if (!UOSCManager::GetString(Message, 0, Key)) return;

        if (Key == "object")
        {
            FString Val;
            if (UOSCManager::GetString(Message, 1, Val))
            {
                FString NewSubject = Val.Equals("clear", ESearchCase::IgnoreCase) ? "" : Val;
                if (NewSubject != CurrentSubject)
                {
                    CurrentSubject = NewSubject;
                    UE_LOG(LogFrostDirector, Log, TEXT("Subject Changed: %s"), *CurrentSubject);

                    // Force a faster transition for explicit subject changes
                    if (bCanProcessTransition)
                    {
                        ExecuteTransition(ConstructPromptString(), 10);
                    }
                    else
                    {
                        // Buffer it with high priority
                        PendingBufferedPrompt = ConstructPromptString();
                        PendingBufferedSteps = 10;
                    }
                }
            }
        }
        else if (Key == "lorastr")
        {
            float Val;
            if (UOSCManager::GetFloat(Message, 1, Val))
            {
                if (UDaydreamBridgeSubsystem* Bridge = GetGameInstance()->GetSubsystem<UDaydreamBridgeSubsystem>())
                {
                    Bridge->UpdateLoRA(Val);
                }
            }
        }
        else if (Key == "reset")
        {
            float Val;
            if (UOSCManager::GetFloat(Message, 1, Val) && Val > 0.5f)
            {
                if (UDaydreamBridgeSubsystem* Bridge = GetGameInstance()->GetSubsystem<UDaydreamBridgeSubsystem>())
                {
                    Bridge->ResetCache();
                    UE_LOG(LogFrostDirector, Warning, TEXT("Manual Cache Reset Triggered"));
                }
            }
        }
    }
}

void UFrostDirectorSubsystem::RequestGatedUpdate(int32 Steps)
{
    FString FinalPrompt = ConstructPromptString();

    // 1. Redundancy Check
    if (FinalPrompt == LastSentPrompt) return;

    // 2. Gate Check
    if (bCanProcessTransition)
    {
        ExecuteTransition(FinalPrompt, Steps);
    }
    else
    {
        // Buffer this update to run when the gate opens
        PendingBufferedPrompt = FinalPrompt;
        PendingBufferedSteps = Steps;
    }
}

void UFrostDirectorSubsystem::ExecuteTransition(FString Prompt, int32 Steps)
{
    UDaydreamBridgeSubsystem* Bridge = GetGameInstance()->GetSubsystem<UDaydreamBridgeSubsystem>();
    if (!Bridge || !Bridge->IsConnected()) return;

    // Close the Gate
    bCanProcessTransition = false;

    LastSentPrompt = Prompt;
    PendingBufferedPrompt = ""; // Clear buffer since we are sending now

    Bridge->TriggerTransition(Prompt, Steps);

    // Start Cooldown Timer
    if (UGameInstance* GI = GetGameInstance())
    {
        GI->GetTimerManager().SetTimer(
            CooldownTimerHandle,
            this,
            &UFrostDirectorSubsystem::ResetTransitionGate,
            PROMPT_UPDATE_INTERVAL,
            false
        );
    }
}

void UFrostDirectorSubsystem::ResetTransitionGate()
{
    bCanProcessTransition = true;

    // If we have a buffered prompt waiting, fire it immediately
    // This handles updates that happened while the gate was closed
    if (!PendingBufferedPrompt.IsEmpty() && PendingBufferedPrompt != LastSentPrompt)
    {
        ExecuteTransition(PendingBufferedPrompt, PendingBufferedSteps);
    }
}

FString UFrostDirectorSubsystem::ConstructPromptString()
{
    FString Result = TEXT("vox_aurora, ");
    Result += CurrentAdjectives + TEXT(", ") + CurrentMotion + TEXT(", ") + CurrentColors;

    if (!CurrentSubject.IsEmpty())
    {
        Result += FString::Printf(TEXT(", ethereal aurora borealis forming the vague shape of a %s, made of wispy faint light, celestial, translucent"), *CurrentSubject);
    }

    Result += TEXT(", volumetric lighting, 8k, loop, seamless");
    return Result;
}

bool UFrostDirectorSubsystem::IsTickable() const
{
    return !IsTemplate() && GetGameInstance() != nullptr;
}

TStatId UFrostDirectorSubsystem::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrostDirectorSubsystem, STATGROUP_Tickables);
}

void UFrostDirectorSubsystem::StartOSCListener()
{
    OSCServer = UOSCManager::CreateOSCServer(TEXT("0.0.0.0"), OSC_PORT, false, true, TEXT("FrostDirector"));
    if (IsValid(OSCServer))
    {
        OSCServer->OnOscMessageReceived.AddDynamic(this, &UFrostDirectorSubsystem::OnOSCReceived);
        UE_LOG(LogFrostDirector, Log, TEXT("Frost Director Listening on Port %d"), OSC_PORT);
    }
}

void UFrostDirectorSubsystem::StopOSCListener()
{
    if (IsValid(OSCServer)) OSCServer->Stop();
    OSCServer = nullptr;
}

FString UFrostDirectorSubsystem::GetCurrentConstructedPrompt() const
{
    return const_cast<UFrostDirectorSubsystem*>(this)->ConstructPromptString();
}