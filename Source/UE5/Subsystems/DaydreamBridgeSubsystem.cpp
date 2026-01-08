#include "Subsystems/DaydreamBridgeSubsystem.h"

DEFINE_LOG_CATEGORY(LogDaydreamBridge);

void UDaydreamBridgeSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);

    ScopeClient = NewObject<UDaydreamScopeClient>(this);

    // Bind Internal Events -> Bridge Events
    ScopeClient->OnConnectionError.AddDynamic(this, &UDaydreamBridgeSubsystem::HandleClientError);
    ScopeClient->OnStreamReady.AddDynamic(this, &UDaydreamBridgeSubsystem::HandleStreamReady);

    // Auto-Connect
    Connect();
}

void UDaydreamBridgeSubsystem::Deinitialize()
{
    ScopeClient = nullptr;
    Super::Deinitialize();
}

void UDaydreamBridgeSubsystem::Connect()
{
    if (ScopeClient)
    {
        ScopeClient->ConnectToBridge();
    }
}

void UDaydreamBridgeSubsystem::RestartSession()
{
    if (ScopeClient)
    {
        ScopeClient->RestartPipeline();
    }
}

UTexture* UDaydreamBridgeSubsystem::GetVideoTexture() const
{
    if (ScopeClient && ScopeClient->VideoTexture)
    {
        return ScopeClient->VideoTexture;
    }
    return nullptr;
}

bool UDaydreamBridgeSubsystem::IsConnected() const
{
    return ScopeClient && ScopeClient->IsStreamReady();
}

// --- COMMANDS ---

void UDaydreamBridgeSubsystem::TriggerTransition(FString NewPrompt, int32 Steps)
{
    if (ScopeClient)
    {
        ScopeClient->TransitionToPrompt(NewPrompt, Steps);

        if (OnDataSent.IsBound()) OnDataSent.Broadcast();
    }
}

void UDaydreamBridgeSubsystem::UpdatePrompt(FString NewPrompt)
{
    if (ScopeClient)
    {
        // Treat as a 0-step transition or use a specific update type
        // For now, we reuse TransitionToPrompt with 0 steps for instant cut
        ScopeClient->TransitionToPrompt(NewPrompt, 0);

        if (OnDataSent.IsBound()) OnDataSent.Broadcast();
    }
}

void UDaydreamBridgeSubsystem::UpdateLoRA(float Strength)
{
    if (ScopeClient)
    {
        // ensures the JSON "type" is "updateLora" and the field is "scale".
        ScopeClient->UpdateLoraStrength(Strength);

        if (OnDataSent.IsBound()) OnDataSent.Broadcast();
    }
}

void UDaydreamBridgeSubsystem::ResetCache()
{
    if (ScopeClient)
    {
        //  ensures the JSON "type" is "resetCache".
        ScopeClient->ResetGenerationCache();

        if (OnDataSent.IsBound()) OnDataSent.Broadcast();
    }
}

void UDaydreamBridgeSubsystem::SendArbitraryJSON(FString JsonString)
{
    if (ScopeClient)
    {
        ScopeClient->SendParametersString(JsonString);

        if (OnDataSent.IsBound()) OnDataSent.Broadcast();
    }
}

// --- CALLBACKS ---

void UDaydreamBridgeSubsystem::HandleClientError(FString ErrorMsg)
{
    if (OnBridgeError.IsBound()) OnBridgeError.Broadcast(ErrorMsg);
}

void UDaydreamBridgeSubsystem::HandleStreamReady()
{
    if (OnBridgeStreamReady.IsBound()) OnBridgeStreamReady.Broadcast();
}