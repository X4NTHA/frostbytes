#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Tickable.h"
#include "OSCMessage.h"
#include "OSCServer.h"
#include "Engine/EngineTypes.h"
#include "FrostDirectorSubsystem.generated.h"

DECLARE_LOG_CATEGORY_EXTERN(LogFrostDirector, Log, All);

// Forward decls
class UOSCServer;
class UDaydreamBridgeSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFrostIntensityChanged, float, Intensity);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFrostHighsChanged, float, Highs);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFrostAtmosphereChanged, float, Atmosphere);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FFrostWeatherChanged, float, Weather);

UCLASS()
class FROSTBYTES_API UFrostDirectorSubsystem : public UGameInstanceSubsystem, public FTickableGameObject
{
    GENERATED_BODY()

public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    virtual void Deinitialize() override;

    virtual void Tick(float DeltaTime) override;
    virtual bool IsTickable() const override;
    virtual TStatId GetStatId() const override;

    UFUNCTION(BlueprintPure, Category = "Frost|Director")
    FString GetCurrentConstructedPrompt() const;

    UPROPERTY(BlueprintAssignable) FFrostIntensityChanged OnIntensityChanged;
    UPROPERTY(BlueprintAssignable) FFrostHighsChanged OnHighsChanged;
    UPROPERTY(BlueprintAssignable) FFrostAtmosphereChanged OnAtmosphereChanged;
    UPROPERTY(BlueprintAssignable) FFrostWeatherChanged OnWeatherChanged;

private:
    static const float PROMPT_UPDATE_INTERVAL;
    static const int32 OSC_PORT = 7001;

    // Smoothing Constants
    const float BASS_DECAY = 2.0f;
    const float BASS_SMOOTH = 10.0f;
    const float HIGHS_DECAY = 1.5f;
    const float HIGHS_SMOOTH = 8.0f;
    const float MIDS_DECAY = 1.2f;
    const float MIDS_SMOOTH = 6.0f;
    const float WEATHER_SMOOTH = 2.0f;

    // Prompt State
    FString CurrentSubject;
    FString CurrentAdjectives;
    FString CurrentMotion;
    FString CurrentColors;

    FString LastSentSubject;
    FString LastSentPrompt;

    // Audio State
    float TargetIntensity; float CurrentIntensity;
    float TargetHighs; float CurrentHighs;
    float TargetMids; float CurrentMids;
    float TargetDensity; float CurrentDensity;

    UPROPERTY()
    TObjectPtr<UOSCServer> OSCServer;

    UFUNCTION()
    void OnOSCReceived(const FOSCMessage& Message, const FString& IPAddress, int32 Port);

    void StartOSCListener();
    void StopOSCListener();
    FString ConstructPromptString();

    // Gated Logic
    bool bCanProcessTransition;
    FString PendingBufferedPrompt;
    int32 PendingBufferedSteps;
    FTimerHandle CooldownTimerHandle;

    // Internal helpers
    void RequestGatedUpdate(int32 Steps);
    void ExecuteTransition(FString Prompt, int32 Steps);

    UFUNCTION()
    void ResetTransitionGate();
};